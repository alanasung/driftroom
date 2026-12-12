/* Compare the core with closed-form solutions, measure each integrator's convergence order,
 * and write the numbers to a CSV. Exits non-zero if any case misses its stated bound.
 * This file may use libm's sin and cos; the core may not. */
#include "../core/sim.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static FILE *csv;
static int failures;

static void record(const char *test, const char *method, double h, double error, double order,
                   int ok, const char *rule)
{
    fprintf(csv, "%s,%s,%g,%.6e,", test, method, h, error);
    if (isnan(order)) fprintf(csv, ",");
    else fprintf(csv, "%.3f,", order);
    fprintf(csv, "%s,%s\n", rule, ok ? "ok" : "FAIL");
    if (!ok) { failures++; printf("FAIL %s %s h=%g error=%g order=%g (%s)\n", test, method, h, error, order, rule); }
}

typedef void (*stepper)(const params *, const forcing *, state *, double);

static state integrate(stepper step, const params *p, const forcing *f, state s, double T, double h)
{
    long n = lround(T / h);
    for (long i = 0; i < n; i++) step(p, f, &s, h);
    return s;
}

static double quat_error(quat a, quat b)
{
    double plus = 0, minus = 0, x[4] = { a.w, a.x, a.y, a.z }, y[4] = { b.w, b.x, b.y, b.z };
    for (int i = 0; i < 4; i++) { plus += pow(x[i] + y[i], 2); minus += pow(x[i] - y[i], 2); }
    return 2 * sqrt(fmin(plus, minus)); /* about the angle between them, rad */
}

static quat about(vec3 axis, double angle)
{
    double n = norm(axis), s = sin(angle / 2) / n;
    return (quat){ cos(angle / 2), axis.x * s, axis.y * s, axis.z * s };
}

typedef double (*error_of)(stepper, double h);

/* Halve h repeatedly and fit the order from each pair. */
static void ladder(const char *name, error_of err, double h0, int levels, double euler_lo,
                   double euler_hi, double rk_lo, double rk_hi)
{
    const struct { const char *name; stepper f; double lo, hi; } m[] = {
        { "euler", step_euler, euler_lo, euler_hi }, { "rk4", step_rk4, rk_lo, rk_hi } };
    for (int k = 0; k < 2; k++) {
        double last = NAN, h = h0;
        for (int i = 0; i < levels; i++, h /= 2) {
            double e = err(m[k].f, h), order = i ? log2(last / e) : NAN;
            char rule[64] = "reference";
            int ok = 1;
            if (i == levels - 1) { /* judged on the finest pair */
                snprintf(rule, sizeof rule, "order in [%g; %g]", m[k].lo, m[k].hi);
                ok = order >= m[k].lo && order <= m[k].hi;
            }
            record(name, m[k].name, h, e, order, ok, rule);
            last = e;
        }
    }
}

/* 1. Symmetric top: the body precesses about the fixed angular momentum at |L|/A while it
 *    turns about its own axis at -(C-A)/A * w3. */
static double precession(stepper step, double h)
{
    params p; params_default(&p);
    double A = p.inertia[1], C = p.inertia[2], T = 20, spin = 0.8, tilt = 0.3;
    p.inertia[0] = A;
    forcing f = { .features = F_ATT };
    state s = { .q = { 1, 0, 0, 0 }, .w = { tilt, 0, spin } };
    state e = integrate(step, &p, &f, s, T, h);
    double slip = (C - A) / A * spin;
    vec3 L = { A * tilt, 0, C * spin };
    quat exact = qmul(about(L, norm(L) / A * T), about(v3(0, 0, 1), -slip * T));
    vec3 w = { tilt * cos(slip * T), tilt * sin(slip * T), spin };
    return quat_error(e.q, exact) + norm(sub(e.w, w));
}

/* 2. Asymmetric top with the robot's real inertia: Jacobi elliptic functions. */
static void jacobi(double u, double m, double *sn, double *cn, double *dn)
{
    double a[16], c[16], b = sqrt(1 - m), phi;
    int n = 0;
    a[0] = 1; c[0] = sqrt(m);
    while (fabs(c[n]) > 1e-16 && n < 14) {
        a[n + 1] = (a[n] + b) / 2; c[n + 1] = (a[n] - b) / 2; b = sqrt(a[n] * b); n++;
    }
    phi = ldexp(a[n] * u, n);
    for (; n > 0; n--) phi = (phi + asin(c[n] / a[n] * sin(phi))) / 2;
    *sn = sin(phi); *cn = cos(phi); *dn = sqrt(1 - m * *sn * *sn);
}

static double tumbling(stepper step, double h)
{
    params p; params_default(&p);
    /* Ordered I1 < I2 < I3 the axes are y, x, z; (y, x, -z) is the right-handed choice. */
    double I1 = p.inertia[1], I2 = p.inertia[0], I3 = p.inertia[2], a = 0.5, c = 0.9, T = 38.4;
    forcing f = { .features = F_ATT };
    state s = { .q = { 1, 0, 0, 0 }, .w = { 0, a, -c } };
    state e = integrate(step, &p, &f, s, T, h);
    double E2 = I1 * a * a + I3 * c * c, M2 = I1 * I1 * a * a + I3 * I3 * c * c;
    if (M2 <= E2 * I2) { printf("tumbling: wrong branch\n"); exit(2); }
    double rate = sqrt((I3 - I2) * (M2 - E2 * I1) / (I1 * I2 * I3));
    double m = (I2 - I1) * (E2 * I3 - M2) / ((I3 - I2) * (M2 - E2 * I1));
    double sn, cn, dn;
    jacobi(rate * T, m, &sn, &cn, &dn);
    vec3 w = { sqrt((E2 * I3 - M2) / (I2 * (I3 - I2))) * sn, a * cn, -c * dn };
    return norm(sub(e.w, w));
}

/* 3. Constant push against quadratic drag: v = vt tanh(t/tau), x = vt tau ln cosh(t/tau). */
static double terminal(stepper step, double h)
{
    params p; params_default(&p);
    p.cooling_push = 0;
    double F = 0.3, T = 60;
    forcing f = { .target = { F }, .features = F_AIR };
    state e = integrate(step, &p, &f, (state){ .q = { 1, 0, 0, 0 } }, T, h);
    double vt = sqrt(2 * F / (p.air_density * p.drag_cd * p.drag_area)), tau = p.mass * vt / F;
    return fabs(e.v.x - vt * tanh(T / tau)) + fabs(e.p.x - vt * tau * log(cosh(T / tau)));
}

/* 4. First-order thrust lag. */
static double lag_response(stepper step, double h)
{
    params p; params_default(&p);
    double F = 0.3, T = 0.6, tau = p.lag;
    forcing f = { .target = { F }, .features = F_LAG };
    state e = integrate(step, &p, &f, (state){ .q = { 1, 0, 0, 0 } }, T, h);
    return fabs(e.v.x - F / p.mass * (T - tau * (1 - exp(-T / tau))));
}

static void bound(const char *test, const char *method, double h, double err, double limit)
{
    char rule[64];
    snprintf(rule, sizeof rule, "below %g", limit);
    record(test, method, h, err, NAN, err < limit, rule);
}

static void conservation(stepper step, const char *name, double h, double limit)
{
    params p; params_default(&p);
    const double *I = p.inertia;
    forcing f = { .features = F_ATT };
    state s = { .v = { 0.1, -0.2, 0.05 }, .q = { 1, 0, 0, 0 }, .w = { 0.5, 0.3, -0.4 } };
    vec3 L0 = { I[0] * 0.5, I[1] * 0.3, I[2] * -0.4 };
    double E0 = I[0] * .25 + I[1] * .09 + I[2] * .16, worstL = 0, worstE = 0;
    for (long i = 0; i < lround(150 / h); i++) { /* as long as a whole run */
        step(&p, &f, &s, h);
        vec3 L = rotate(s.q, v3(I[0] * s.w.x, I[1] * s.w.y, I[2] * s.w.z));
        double E = I[0] * s.w.x * s.w.x + I[1] * s.w.y * s.w.y + I[2] * s.w.z * s.w.z;
        worstL = fmax(worstL, norm(sub(L, L0)) / norm(L0));
        worstE = fmax(worstE, fabs(E - E0) / E0);
    }
    bound("angular momentum drift over 150 s (relative)", name, h, worstL, limit);
    bound("rotational energy drift over 150 s (relative)", name, h, worstE, limit);
    bound("linear momentum drift over 150 s (relative)", name, h,
          norm(sub(s.v, v3(0.1, -0.2, 0.05))) / norm(v3(0.1, -0.2, 0.05)), 1e-12);
}

/* 5. Flat landing on a wall. While touching, depth follows x(t) = v0/wd exp(-zeta w t) sin(wd t).
 *    A wall cannot pull, so contact ends when the force k x + c x' returns to zero, which is
 *    before the depth does. The rebound ratio is the speed at that moment over v0. */
static void bounce(double zeta)
{
    params p; params_default(&p);
    memset(p.com, 0, sizeof p.com);
    double w = sqrt(p.wall_k / p.mass), wd = w * sqrt(1 - zeta * zeta), v0 = 0.08;
    p.wall_c = 2 * zeta * sqrt(p.wall_k * p.mass);
    /* force k x + c xdot = 0  =>  tan(wd t) = -2 zeta sqrt(1-zeta^2) / (1 - 2 zeta^2) */
    double t = (M_PI - atan2(2 * zeta * sqrt(1 - zeta * zeta), 1 - 2 * zeta * zeta)) / wd;
    double exact = -exp(-zeta * w * t) * (cos(wd * t) - zeta * w / wd * sin(wd * t));
    forcing f = { .features = F_WALL | F_ATT };
    state s = { .p = { p.room[0] - p.half_size - 0.01, 1.1, 1.1 }, .v = { v0, 0, 0 }, .q = { 1, 0, 0, 0 } };
    state e = integrate(step_rk4, &p, &f, s, 1.0, 0.004);
    char name[64];
    snprintf(name, sizeof name, "wall rebound ratio (damping %g; exact %.4f)", zeta, exact);
    bound(name, "rk4", 0.004, fabs(-e.v.x / v0 - exact), 0.01);
}

/* Largest pure force and torque the allocation model can deliver, beside the published ones. */
static int write_limits(const char *path)
{
    static const char *axis[6] = { "force x (N)", "force y (N)", "force z (N)",
                                   "torque x (N m)", "torque y (N m)", "torque z (N m)" };
    /* ATMOS paper, table 1. It gives one torque and does not say about which axis. */
    static const char *published[6] = { "0.849", "0.406", "", "0.126", "0.126", "0.126" };
    FILE *f = fopen(path, "w");
    if (!f) { perror(path); return 1; }
    fprintf(f, "limit,model,model_centred_mass,published\n");
    for (int i = 0; i < 6; i++) {
        params p; params_default(&p);
        double W[6] = { 0 };
        allocation real, centred;
        W[i] = 100;
        allocate(&p, W, &real);
        memset(p.com, 0, sizeof p.com);
        allocate(&p, W, &centred);
        fprintf(f, "%s,%.4f,%.4f,%s\n", axis[i], real.wrench[i], centred.wrench[i], published[i]);
    }
    return fclose(f) != 0;
}

int main(int argc, char **argv)
{
    if (argc > 2 && write_limits(argv[2])) return 2;
    csv = argc > 1 ? fopen(argv[1], "w") : stdout;
    if (!csv) { perror(argv[1]); return 2; }
    fprintf(csv, "case,method,step_s,error,order,rule,status\n");
    ladder("symmetric top precession", precession, 0.16, 6, 0.9, 1.2, 3.9, 4.1);
    ladder("asymmetric top (Jacobi elliptic)", tumbling, 0.64, 6, 0.9, 1.2, 3.9, 4.1);
    ladder("approach to terminal velocity", terminal, 4, 5, 0.9, 1.1, 3.8, 4.2);
    ladder("thrust lag", lag_response, 0.06, 5, 0.9, 1.1, 3.8, 4.2);
    conservation(step_rk4, "rk4", 0.004, 1e-10);
    conservation(step_euler, "euler", 0.02, 0.05);
    bounce(0);
    bounce(0.2155);
    if (csv != stdout) fclose(csv);
    printf("validate: %s\n", failures ? "FAILED" : "all cases within bounds");
    return failures != 0;
}
