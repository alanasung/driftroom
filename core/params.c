#include "sim.h"

#include <stddef.h>

/* Sources are listed in docs/parameters.md. [C] = cited there, [A] = assumed. */
void params_default(params *p)
{
    static const params d = {
        .mass = 9.583788668,                                    /* [C] */
        .inertia = { 0.153427995, 0.14271405, 0.162302759 },    /* [C] */
        .com = { 0.003713818, -0.000326347, -0.002532192 },     /* [C] */
        .half_size = 0.15875,                                   /* [C] 12.5 in cube */
        .module_thrust = 0.4245,                                /* [C] half of 0.849 N on x */
        .lag = 0.15,                                            /* [A] */
        .air_density = 1.2,                                     /* [C] */
        .drag_cd = 1.05,                                        /* [C] */
        .drag_area = 0.092903,                                  /* [C] */
        .airflow_min = 0.0762, .airflow_max = 0.2032,           /* [C] 15 to 40 ft/min */
        .cooling_push = 0.017,                                  /* [A] 2% of max; source says <5% */
        .wall_k = 9455.0, .wall_c = 129.7, .wall_mu = 0.3,      /* [A] about 0.1 s contact, e about 0.5 */
        .room = { 5.0, 2.2, 2.2 },                              /* [A] */
        .delay = 0.2,                                           /* [A] */
        .pos_sigma = 0.0283, .pos_white = 0.009, .pos_tau = 10, /* [C] total, [A] split and tau */
        .vel_sigma = 0.005,                                     /* [A] */
        .att_sigma = 0.0159, .att_white = 0.005, .att_tau = 10, /* [C] total, [A] split and tau */
        .gyro_sigma = 0.002,                                    /* [A] */
        /* The task is this project's own invention. */
        .tick = 0.2, .time_limit = 150.0, .hold_time = 5.0,
        .tol_pos = 0.10, .tol_cos = 0.984807753012208 /* cos 10 deg */,
        .tol_speed = 0.03, .tol_spin = 0.0872664625997165 /* 5 deg/s */,
        .bump_speed = 0.10,
        .start = { 0.8, 1.1, 1.1 }, .start_jitter = 0.15,
        .goal = { { 2.6, 1.5, 1.3 }, { 4.2, 0.7, 0.9 } },
        .aim = { { 0, 1, 0 }, { 0, 0, -1 } },
    };
    *p = d;
}

static const struct { const char *name; size_t at; int count; } FIELDS[] = {
#define ONE(f) { #f, offsetof(params, f) / sizeof(double), 1 }
#define MANY(f, n) { #f, offsetof(params, f) / sizeof(double), n }
    ONE(mass), MANY(inertia, 3), MANY(com, 3), ONE(half_size), ONE(module_thrust), ONE(lag),
    ONE(air_density), ONE(drag_cd), ONE(drag_area), ONE(airflow_min), ONE(airflow_max),
    ONE(cooling_push), ONE(wall_k), ONE(wall_c), ONE(wall_mu), MANY(room, 3), ONE(delay),
    ONE(pos_sigma), ONE(pos_white), ONE(pos_tau), ONE(vel_sigma), ONE(att_sigma),
    ONE(att_white), ONE(att_tau), ONE(gyro_sigma), ONE(tick), ONE(time_limit), ONE(hold_time),
    ONE(tol_pos), ONE(tol_cos), ONE(tol_speed), ONE(tol_spin), ONE(bump_speed), MANY(start, 3),
    ONE(start_jitter), MANY(goal, 6), MANY(aim, 6),
};

const char *params_name(int i)
{
    for (size_t k = 0; k < sizeof FIELDS / sizeof *FIELDS; k++)
        if (i >= (int)FIELDS[k].at && i < (int)FIELDS[k].at + FIELDS[k].count) return FIELDS[k].name;
    return NULL;
}
