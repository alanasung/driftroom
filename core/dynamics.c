#include "sim.h"

#include <math.h>
#include <string.h>

static void pack(const state *s, double y[STATE_N])
{
    double v[STATE_N] = { s->p.x, s->p.y, s->p.z, s->v.x, s->v.y, s->v.z, s->q.w, s->q.x, s->q.y,
                          s->q.z, s->w.x, s->w.y, s->w.z };
    memcpy(v + 13, s->wrench, sizeof s->wrench);
    memcpy(y, v, sizeof v);
}

static void unpack(const double y[STATE_N], state *s)
{
    s->p = v3(y[0], y[1], y[2]);
    s->v = v3(y[3], y[4], y[5]);
    s->q = (quat){ y[6], y[7], y[8], y[9] };
    s->w = v3(y[10], y[11], y[12]);
    memcpy(s->wrench, y + 13, sizeof s->wrench);
}

/* Each corner of the cube is a one-sided spring and damper with smoothed Coulomb friction. */
double wall_contact(const params *p, const state *s, vec3 *force, vec3 *torque)
{
    double fastest = 0.0;
    *force = *torque = v3(0, 0, 0);
    /* Corners lie within sqrt(3) half-sizes of the middle; 2 leaves room for the offset mass. */
    double reach = 2 * p->half_size;
    if (s->p.x > reach && s->p.x < p->room[0] - reach && s->p.y > reach && s->p.y < p->room[1] - reach
        && s->p.z > reach && s->p.z < p->room[2] - reach) return 0.0;
    for (int corner = 0; corner < 8; corner++) {
        double h = p->half_size;
        vec3 arm = { (corner & 1 ? h : -h) - p->com[0], (corner & 2 ? h : -h) - p->com[1],
                     (corner & 4 ? h : -h) - p->com[2] };
        vec3 world_arm = rotate(s->q, arm);
        vec3 at = add(s->p, world_arm);
        vec3 vel = add(s->v, rotate(s->q, cross(s->w, arm)));
        double pos[3] = { at.x, at.y, at.z }, v[3] = { vel.x, vel.y, vel.z }, f[3] = { 0, 0, 0 };
        for (int axis = 0; axis < 3; axis++) {
            double depth, inward; /* inward: +1 if the wall pushes towards larger coordinates */
            if (pos[axis] < 0) { depth = -pos[axis]; inward = 1; }
            else if (pos[axis] > p->room[axis]) { depth = pos[axis] - p->room[axis]; inward = -1; }
            else continue;
            double approach = -inward * v[axis];
            if (approach > fastest) fastest = approach;
            /* A face landing flat loads four corners, so each carries a quarter. */
            double n = 0.25 * (p->wall_k * depth + p->wall_c * approach);
            if (n <= 0) continue;
            f[axis] += inward * n;
            int a = (axis + 1) % 3, b = (axis + 2) % 3;
            double slip = sqrt(v[a] * v[a] + v[b] * v[b] + 1e-4);
            f[a] -= p->wall_mu * n * v[a] / slip;
            f[b] -= p->wall_mu * n * v[b] / slip;
        }
        vec3 fw = { f[0], f[1], f[2] };
        *force = add(*force, fw);
        *torque = add(*torque, cross(arm, unrotate(s->q, fw)));
    }
    return fastest;
}

void rhs(const params *p, const forcing *f, const state *s, double ds[STATE_N])
{
    vec3 body_force = { s->wrench[0], s->wrench[1], s->wrench[2] };
    vec3 torque = { s->wrench[3], s->wrench[4], s->wrench[5] };
    if (!(f->features & F_LAG)) {
        body_force = v3(f->target[0], f->target[1], f->target[2]);
        torque = v3(f->target[3], f->target[4], f->target[5]);
    }
    vec3 room_force = { 0, 0, 0 };
    if (f->features & F_AIR) {
        /* Cooling air leaves at the back, so it pushes the nose forward. */
        body_force.x += p->cooling_push;
        vec3 rel = sub(s->v, f->airflow);
        room_force = scale(rel, -0.5 * p->air_density * p->drag_cd * p->drag_area * norm(rel));
    }
    if (f->features & F_WALL) {
        vec3 wf, wt;
        wall_contact(p, s, &wf, &wt);
        room_force = add(room_force, wf);
        torque = add(torque, wt);
    }
    vec3 a = scale(add(rotate(s->q, body_force), room_force), 1.0 / p->mass);

    memset(ds, 0, STATE_N * sizeof *ds);
    ds[0] = s->v.x; ds[1] = s->v.y; ds[2] = s->v.z;
    ds[3] = a.x; ds[4] = a.y; ds[5] = a.z;
    if (f->features & F_ATT) {
        quat spin = { 0, s->w.x, s->w.y, s->w.z };
        quat dq = qmul(s->q, spin);
        ds[6] = 0.5 * dq.w; ds[7] = 0.5 * dq.x; ds[8] = 0.5 * dq.y; ds[9] = 0.5 * dq.z;
        const double *I = p->inertia;
        vec3 L = { I[0] * s->w.x, I[1] * s->w.y, I[2] * s->w.z };
        vec3 g = sub(torque, cross(s->w, L)); /* Euler's equations */
        ds[10] = g.x / I[0]; ds[11] = g.y / I[1]; ds[12] = g.z / I[2];
    }
    /* Every nozzle shares one time constant and the map from thrusts to wrench is linear,
     * so lagging the six wrench components equals lagging the twelve nozzles. */
    if (f->features & F_LAG)
        for (int i = 0; i < 6; i++) ds[13 + i] = (f->target[i] - s->wrench[i]) / p->lag;
}

void step_euler(const params *p, const forcing *f, state *s, double h)
{
    double y[STATE_N], k[STATE_N];
    pack(s, y);
    rhs(p, f, s, k);
    for (int i = 0; i < STATE_N; i++) y[i] += h * k[i];
    unpack(y, s);
    s->q = qnormal(s->q);
}

void step_rk4(const params *p, const forcing *f, state *s, double h)
{
    static const double at[4] = { 0, 0.5, 0.5, 1 }, weight[4] = { 1, 2, 2, 1 };
    double y[STATE_N], k[STATE_N] = { 0 }, stage[STATE_N], sum[STATE_N] = { 0 };
    pack(s, y);
    for (int j = 0; j < 4; j++) {
        state t;
        for (int i = 0; i < STATE_N; i++) stage[i] = y[i] + at[j] * h * k[i];
        unpack(stage, &t);
        rhs(p, f, &t, k);
        for (int i = 0; i < STATE_N; i++) sum[i] += weight[j] * k[i];
    }
    for (int i = 0; i < STATE_N; i++) y[i] += h / 6.0 * sum[i];
    unpack(y, s);
    s->q = qnormal(s->q);
}
