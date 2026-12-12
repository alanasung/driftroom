#include "../core/sim.h"
#include "check.h"

#include <math.h>
#include <string.h>

static params P;
static const uint64_t GOLDEN = 0xb5c09d9a66af28c1u;

static void test_allocation(void)
{
    /* Random wrenches: every thrust is non-negative, and the wrench is met or scaled. */
    double worst = 0;
    int saturated = 0, zero_nozzles = 0;
    for (uint64_t k = 0; k < 20000; k++) {
        double W[6];
        double force = k % 2 ? 0.1 : 1.0;
        for (int i = 0; i < 6; i++) W[i] = noise_normal(7, k, (uint64_t)i) * (i < 3 ? force : 0.1 * force);
        allocation a;
        allocate(&P, W, &a);
        double module[2] = { 0, 0 };
        for (int i = 0; i < N_NOZZLES; i++) {
            if (a.thrust[i] < 0) { CHECK(0, "negative thrust"); return; }
            zero_nozzles += a.thrust[i] == 0;
            module[i / 6] += a.thrust[i];
        }
        for (int i = 0; i < 2; i++)
            if (module[i] > P.module_thrust * (1 + 1e-9)) { CHECK(0, "fan over budget"); return; }
        for (int i = 0; i < 6; i++) worst = fmax(worst, fabs(a.wrench[i] - a.scale * W[i]));
        saturated += a.scale < 1;
    }
    CHECK(worst < 1e-9, "wrench error %g", worst);
    CHECK(saturated > 5000 && saturated < 19000, "both branches exercised, saturated=%d", saturated);
    CHECK(zero_nozzles > 20000, "one-way constraint active");
}

static double axis_max(const params *p, int axis)
{
    double W[6] = { 0 };
    W[axis] = 100;
    allocation a;
    allocate(p, W, &a);
    return fabs(a.wrench[axis]);
}

static void test_published_limits(void)
{
    /* With the centre of mass in the middle, x matches by construction. y was not used to set
     * anything, so it tests the shared-fan model. validate.c writes all six to results/. */
    params c = P;
    memset(c.com, 0, sizeof c.com);
    CHECK(fabs(axis_max(&c, 0) - 0.849) < 1e-6, "x %g N", axis_max(&c, 0));
    CHECK(fabs(axis_max(&c, 1) - 0.406) < 0.05 * 0.406, "y %g N", axis_max(&c, 1));
}

static world run_constant(unsigned features, uint64_t seed, const double c[6], int ticks)
{
    world w;
    world_init(&w, &P, features, seed);
    for (int i = 0; i < ticks; i++) world_step(&w, c);
    return w;
}

static void test_repeatable(void)
{
    double c[6] = { 0.05, -0.02, 0.01, 0.002, 0.001, -0.003 };
    world a = run_constant(F_ALL, 3, c, 100), b = run_constant(F_ALL, 3, c, 100);
    CHECK(a.hash == b.hash, "same seed, same hash");
    b = run_constant(F_ALL, 4, c, 100);
    CHECK(a.hash != b.hash, "another seed, another hash");
    c[4] = nextafter(c[4], 1);
    b = run_constant(F_ALL, 3, c, 100);
    CHECK(a.hash != b.hash, "one command bit changes the hash");
}

static void test_golden_hash(void)
{
    /* The same number on every IEEE-754 machine, or logs do not travel between computers.
     * Change it only when the physics is meant to change. */
    double c[6] = { 0.3, -0.2, 0.1, 0.02, 0.01, -0.03 };
    world w = run_constant(F_ALL, 12345, c, 60);
    CHECK(w.hash == GOLDEN, "got 0x%016llx", (unsigned long long)w.hash);
}

static void test_features_do_something(void)
{
    double c[6] = { 0.9, 0.3, 0, 0.01, 0.02, 0.03 };
    uint64_t full = run_constant(F_ALL, 1, c, 20).hash;
    for (int i = 0; i < F_COUNT; i++) {
        if ((1 << i) & (F_DELAY | F_NOISE | F_WALL)) continue; /* sensing: below; wall: below */
        CHECK(run_constant(F_ALL & ~(1u << i), 1, c, 20).hash != full, "feature %d has no effect", i);
    }
    world w;
    world_init(&w, &P, F_ALL & ~F_NOISE, 1);
    world_step(&w, c); world_step(&w, c);
    CHECK(norm(sub(world_sense(&w).pos, w.past[1].pos)) == 0 && norm(sub(w.past[1].pos, w.s.p)) > 0,
          "reading is exactly one tick old");
    world_init(&w, &P, F_ALL & ~F_DELAY, 1);
    CHECK(norm(sub(world_sense(&w).pos, w.s.p)) > 0, "noise moves the reading");
    world_init(&w, &P, 0, 1);
    CHECK(norm(sub(world_sense(&w).pos, w.s.p)) == 0, "ideal sensor is exact");
}

static void test_walls(void)
{
    double c[6] = { 0.8 };
    world w = run_constant(F_ALL & ~F_ATT, 2, c, 400);
    CHECK(w.result == HARD_BUMP && w.hardest_bump > P.bump_speed, "flat out into the end wall");
    w = run_constant(F_ALL & ~(F_WALL | F_ATT), 2, c, 400);
    CHECK(w.s.p.x > P.room[0] + 1, "without walls it flies through");
}

static void test_noise_statistics(void)
{
    /* The total position error should match its published size once split into two parts. */
    double sum = 0;
    long n = 0;
    for (uint64_t seed = 0; seed < 300; seed++) {
        world w;
        double c[6] = { 0 };
        world_init(&w, &P, F_ALL & ~(F_DELAY | F_WALL), seed);
        for (int i = 0; i < 200; i++, n++) {
            vec3 e = sub(world_sense(&w).pos, w.s.p);
            sum += dot(e, e);
            world_step(&w, c);
        }
    }
    double rmse = sqrt(sum / (double)n);
    CHECK(fabs(rmse - 0.0491) < 0.0025, "3-D position RMSE %g m", rmse);
}

static void test_task(void)
{
    /* Sitting still on the point for 5 s is needed; 4.8 s is not enough. */
    world w;
    double c[6] = { 0 };
    world_init(&w, &P, 0, 1);
    w.s.p = world_goal(&w);
    for (int i = 0; i < 24; i++) world_step(&w, c);
    CHECK(w.leg == 0, "not yet");
    world_step(&w, c);
    CHECK(w.leg == 1, "held for 25 ticks");
    w.s.p = world_goal(&w);
    for (int i = 0; i < 25; i++) world_step(&w, c);
    CHECK(w.result == PASSED, "both points held");

    world_init(&w, &P, F_ATT, 1);
    w.s.p = world_goal(&w);
    for (int i = 0; i < 60; i++) world_step(&w, c);
    CHECK(w.leg == 0 && w.held == 0, "facing the wrong way does not count");
}

static void test_blow_up(void)
{
    double c[6] = { 1e300 };
    world w = run_constant(0, 1, c, 60);
    CHECK(w.result == BLEW_UP, "result %d", w.result);
}

int main(void)
{
    params_default(&P);
    test_allocation();
    test_published_limits();
    test_repeatable();
    test_golden_hash();
    test_features_do_something();
    test_walls();
    test_noise_statistics();
    test_task();
    test_blow_up();
    FINISH("core");
}
