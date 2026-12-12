#include "sim.h"

#include <math.h>
#include <string.h>

enum { CH_START = 1, CH_AIR = 10, CH_POS = 20, CH_VEL = 30, CH_ATT = 40, CH_GYRO = 50,
       CH_POS_SLOW = 60, CH_ATT_SLOW = 70 };

static vec3 normal3(const world *w, int channel, double sigma)
{
    uint64_t t = (uint64_t)w->tick;
    return scale(v3(noise_normal(w->seed, t, (uint64_t)channel),
                    noise_normal(w->seed, t, (uint64_t)channel + 1),
                    noise_normal(w->seed, t, (uint64_t)channel + 2)), sigma);
}

static void hash_in(uint64_t *h, double value)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    for (int i = 0; i < 8; i++) { *h ^= (bits >> (8 * i)) & 0xff; *h *= 0x100000001b3u; }
}

static void hash_state(world *w)
{
    const state *s = &w->s;
    const double v[STATE_N] = { s->p.x, s->p.y, s->p.z, s->v.x, s->v.y, s->v.z, s->q.w, s->q.x,
                                s->q.y, s->q.z, s->w.x, s->w.y, s->w.z, s->wrench[0],
                                s->wrench[1], s->wrench[2], s->wrench[3], s->wrench[4],
                                s->wrench[5] };
    for (int i = 0; i < STATE_N; i++) hash_in(&w->hash, v[i]);
    hash_in(&w->hash, w->leg);
    hash_in(&w->hash, w->held);
}

static double slow_sigma(double total, double white)
{
    return sqrt(fmax(0, total * total - white * white));
}

/* Slowly wandering error: first-order Gauss-Markov, started in its steady state. */
static void wander(world *w, vec3 *bias, int channel, double sigma, double tau)
{
    double keep = 1.0 - w->p.tick / tau;
    *bias = add(scale(*bias, keep), normal3(w, channel, sigma * sqrt(1 - keep * keep)));
}

static reading measure(world *w)
{
    reading r = { w->s.p, w->s.v, w->s.q, w->s.w };
    const params *p = &w->p;
    if (w->features & F_NOISE) {
        r.pos = add(r.pos, add(w->pos_bias, normal3(w, CH_POS, p->pos_white)));
        r.vel = add(r.vel, normal3(w, CH_VEL, p->vel_sigma));
        if (w->features & F_ATT) {
            r.att = qmul(r.att, small_turn(add(w->att_bias, normal3(w, CH_ATT, p->att_white))));
            r.spin = add(r.spin, normal3(w, CH_GYRO, p->gyro_sigma));
        }
    }
    return r;
}

static int delay_ticks(const world *w)
{
    if (!(w->features & F_DELAY)) return 0;
    int n = (int)(w->p.delay / w->p.tick + 0.5);
    return n > MAX_DELAY ? MAX_DELAY : n;
}

void world_init(world *w, const params *p, unsigned features, uint64_t seed)
{
    memset(w, 0, sizeof *w);
    w->p = *p;
    w->features = features;
    w->seed = seed;
    w->hash = 0xcbf29ce484222325u;
    w->last_scale = 1.0;
    w->hold_ticks = (int)(p->hold_time / p->tick + 0.5);
    double start[3], flow[3];
    for (int i = 0; i < 3; i++) {
        start[i] = p->start[i] + p->start_jitter * (2 * noise_uniform(seed, 0, CH_START + (uint64_t)i) - 1);
        flow[i] = noise_normal(seed, 0, CH_AIR + (uint64_t)i);
    }
    w->s.p = v3(start[0], start[1], start[2]);
    w->s.q.w = 1;
    vec3 dir = v3(flow[0], flow[1], flow[2]);
    double speed = p->airflow_min
                 + (p->airflow_max - p->airflow_min) * noise_uniform(seed, 0, CH_AIR + 3);
    w->airflow = scale(dir, speed / norm(dir));
    w->pos_bias = normal3(w, CH_POS_SLOW, slow_sigma(p->pos_sigma, p->pos_white));
    w->att_bias = normal3(w, CH_ATT_SLOW, slow_sigma(p->att_sigma, p->att_white));
    reading first = measure(w);
    for (int i = 0; i <= MAX_DELAY; i++) w->past[i] = first;
}

reading world_sense(world *w)
{
    int lag = delay_ticks(w), at = w->tick - lag;
    return w->past[(at < 0 ? 0 : at) % (MAX_DELAY + 1)];
}

vec3 world_goal(const world *w)
{
    const double *g = w->p.goal[w->leg < N_GOALS ? w->leg : N_GOALS - 1];
    return v3(g[0], g[1], g[2]);
}

/* Translation-only levels have nothing to turn, so they ask for the way it already points. */
vec3 world_aim(const world *w)
{
    if (!(w->features & F_ATT)) return v3(1, 0, 0);
    const double *a = w->p.aim[w->leg < N_GOALS ? w->leg : N_GOALS - 1];
    return v3(a[0], a[1], a[2]);
}

static int finite_state(const state *s)
{
    return isfinite(dot(s->p, s->p) + dot(s->v, s->v) + dot(s->w, s->w))
        && isfinite(s->q.w + s->q.x + s->q.y + s->q.z);
}

static int on_station(const world *w)
{
    const params *p = &w->p;
    const state *s = &w->s;
    return norm(sub(s->p, world_goal(w))) < p->tol_pos && norm(s->v) < p->tol_speed
        && norm(s->w) < p->tol_spin && dot(rotate(s->q, v3(1, 0, 0)), world_aim(w)) > p->tol_cos;
}

void world_step(world *w, const double command[6])
{
    if (w->result != RUNNING) return;
    const params *p = &w->p;
    forcing f = { .airflow = w->airflow, .features = w->features };
    double want[6];
    memcpy(want, command, sizeof want);
    if (!(w->features & F_ATT)) want[3] = want[4] = want[5] = 0;
    if (w->features & F_SAT) {
        allocation a;
        allocate(p, want, &a);
        memcpy(f.target, a.wrench, sizeof f.target);
        w->last_scale = a.scale;
    } else {
        memcpy(f.target, want, sizeof f.target);
    }
    if (!(w->features & F_LAG)) memcpy(w->s.wrench, f.target, sizeof f.target);

    int fine = (w->features & F_FINE) != 0;
    int n = (int)(p->tick / (fine ? 0.004 : 0.02) + 0.5);
    double h = p->tick / n;
    for (int i = 0; i < n && w->result == RUNNING; i++) {
        if (w->features & F_WALL) {
            vec3 wf, wt;
            double speed = wall_contact(p, &w->s, &wf, &wt);
            int touching = speed > 0 || dot(wf, wf) > 0;
            if (touching && !w->touching) {
                w->hardest_bump = fmax(w->hardest_bump, speed);
                if (speed > p->bump_speed) w->result = HARD_BUMP;
            }
            w->touching = touching;
        }
        if (fine) step_rk4(p, &f, &w->s, h);
        else step_euler(p, &f, &w->s, h);
        if (!finite_state(&w->s)) w->result = BLEW_UP;
    }
    w->tick++;
    if (w->result == RUNNING) {
        wander(w, &w->pos_bias, CH_POS_SLOW, slow_sigma(p->pos_sigma, p->pos_white), p->pos_tau);
        wander(w, &w->att_bias, CH_ATT_SLOW, slow_sigma(p->att_sigma, p->att_white), p->att_tau);
        w->past[w->tick % (MAX_DELAY + 1)] = measure(w);
        w->held = on_station(w) ? w->held + 1 : 0;
        if (w->held >= w->hold_ticks) { w->held = 0; w->leg++; }
        if (w->leg == N_GOALS) w->result = PASSED;
        else if (w->tick * p->tick >= p->time_limit - 1e-9) w->result = OUT_OF_TIME;
    }
    hash_state(w);
}
