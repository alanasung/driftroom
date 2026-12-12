#include "diagnose.h"

#include <math.h>

static void fit_add(fit *f, vec3 command, vec3 error, vec3 rate)
{
    f->ee += dot(error, error);
    f->er += dot(error, rate);
    f->rr += dot(rate, rate);
    f->ce += dot(command, error);
    f->cr += dot(command, rate);
    f->cc += dot(command, command);
    f->n++;
}

/* Best a, b in command = a * error - b * rate. Returns the share of the command explained. */
static double fit_solve(const fit *f, double *a, double *b)
{
    double det = f->ee * f->rr - f->er * f->er;
    *a = *b = 0;
    if (f->n < 10 || f->cc <= 0 || det <= 1e-12 * f->ee * f->rr) return 0;
    *a = (f->ce * f->rr - f->cr * f->er) / det;
    double r = (f->cr * f->ee - f->ce * f->er) / det;
    *b = -r;
    return (*a * f->ce + r * f->cr) / f->cc;
}

static double damping(double a, double b, double inertia)
{
    return b / (2 * sqrt(a * inertia));
}

/* The same turn arrow that Flyer.aimError() gives the student. */
static vec3 aim_error(const reading *r, vec3 aim)
{
    vec3 want = unrotate(r->att, aim), axis = v3(0, -want.z, want.y);
    double s = norm(axis);
    return s < 1e-9 ? v3(0, 0, 0) : scale(axis, atan2(s, want.x) / s);
}

void evidence_add(evidence *e, const world *w, const reading *seen, const double command[6])
{
    vec3 goal = world_goal(w), push = v3(command[0], command[1], command[2]);
    vec3 turn = v3(command[3], command[4], command[5]);
    vec3 to_goal = sub(goal, seen->pos);
    vec3 eb = unrotate(seen->att, to_goal), vb = unrotate(seen->att, seen->vel);

    fit_add(&e->push_all, push, eb, vb);
    if (4 * seen->att.w * seen->att.w - 1 < 2.732) { /* trace of the rotation: turned over 30 deg */
        fit_add(&e->push_robot, push, eb, vb);
        fit_add(&e->push_room, push, to_goal, seen->vel);
    }
    fit_add(&e->turn, turn, aim_error(seen, world_aim(w)), seen->spin);

    double distance = norm(to_goal), speed = norm(seen->vel);
    if (e->ticks == 0) for (int i = 0; i < N_GOALS; i++) { e->closest[i] = 1e9; e->best_aim[i] = -1; }
    double truly = norm(sub(goal, w->s.p));
    if (truly < e->closest[w->leg]) {
        e->closest[w->leg] = truly;
        e->pass_speed = norm(w->s.v);
    }
    e->pushed += norm(push);
    e->best_aim[w->leg] = fmax(e->best_aim[w->leg], dot(rotate(w->s.q, v3(1, 0, 0)), world_aim(w)));
    if (distance < 0.6 && speed > 0.05) {
        e->near_moving++;
        e->near_braking += dot(push, vb) < -0.02 * speed;
    }
    if (distance < 0.15) e->arrived = 1;
    if (e->arrived) { e->after_arrival++; e->idle_after_arrival += norm(push) < 0.005; }
    e->strong_turn += norm(turn) > 0.15; /* twice what the fans can do */
    e->huge_turn += norm(turn) > 0.8;    /* ten times */
    e->max_spin = fmax(e->max_spin, norm(seen->spin));
    e->last_distance = distance;
    e->ticks++;
}

int diagnose(const evidence *e, const world *w, finding out[MAX_FINDINGS])
{
    int n = 0;
    /* The air alone can carry an idle robot past the point or into a wall. */
    int tried = e->pushed > 0.01 * e->ticks;
#define FOUND(c, v) do { if (n < MAX_FINDINGS) out[n++] = (finding){ c, v }; } while (0)
    double a, b, ra, rb;
    double in_robot = fit_solve(&e->push_robot, &a, &b), in_room = fit_solve(&e->push_room, &ra, &rb);
    if (in_room > 0.6 && in_room > in_robot + 0.2 && ra > 0) FOUND("wrong_frame", in_room);

    if (e->strong_turn > 0.5 * e->ticks || e->huge_turn > 0.2 * e->ticks) {
        FOUND("turn_too_strong", (double)e->strong_turn / e->ticks);
    } else {
        double fits = fit_solve(&e->turn, &a, &b);
        if (fits > 0.5 && a > 0 && e->max_spin > 0.3 && damping(a, b, w->p.inertia[2]) < 0.15)
            FOUND("spin_not_stopped", e->max_spin);
    }

    if (!tried) FOUND("barely_pushed", e->pushed / e->ticks);

    if (n == 0) {
        double fits = fit_solve(&e->push_all, &a, &b);
        int springy = fits > 0.5 && a > 0 && damping(a, b, w->p.mass) < 0.15;
        int coasting = e->near_moving >= 5 && e->pass_speed > 0.05
                    && e->near_braking < 0.15 * e->near_moving;
        if (springy || coasting) FOUND("no_brakes", e->pass_speed);
    }
    if (w->result == HARD_BUMP) FOUND("hit_wall", w->hardest_bump);
    if (w->result == BLEW_UP) FOUND("blew_up", 0);
    int leg = w->leg < N_GOALS ? w->leg : 0;
    if (n == 0 && e->arrived && e->best_aim[leg] < w->p.tol_cos)
        FOUND("never_faced", acos(fmax(-1, e->best_aim[leg])) * 180 / M_PI);
    /* Also offered as a second cause after a bump, where "brake sooner" alone would mislead. */
    if ((n == 0 || w->result == HARD_BUMP) && tried && e->limited > 0.3 * e->ticks) FOUND("full_power", (double)e->limited / e->ticks);
    if (n == 0 && e->arrived && e->idle_after_arrival > 0.5 * e->after_arrival)
        FOUND("drifted_off", e->last_distance);
    if (n == 0 && !e->arrived) FOUND("never_arrived", e->closest[0]);
    if (n == 0) FOUND("never_settled", e->closest[leg]);
    return n;
}
