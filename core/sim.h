/* Six-degree-of-freedom free-flyer core.
 *
 * Everything in core/ uses only + - * / and sqrt on IEEE-754 doubles, all of which
 * are correctly rounded, and is compiled with -ffp-contract=off. No sin, exp or log:
 * those differ between C libraries and would break bit-for-bit replay across machines.
 */
#ifndef DRIFTROOM_SIM_H
#define DRIFTROOM_SIM_H

#include <stdint.h>

typedef struct { double x, y, z; } vec3;
typedef struct { double w, x, y, z; } quat; /* rotates robot-frame vectors into the room frame */

/* Each bit is one thing a simpler simulator leaves out. */
enum {
    F_FINE  = 1 << 0, /* RK4 at 4 ms instead of explicit Euler at 20 ms */
    F_ATT   = 1 << 1, /* the robot turns; off = translation only, nose always on target */
    F_WALL  = 1 << 2, /* walls push back, and a hard bump ends the run */
    F_SAT   = 1 << 3, /* twelve one-way nozzles sharing two fans; off = any push is delivered */
    F_LAG   = 1 << 4, /* thrust follows the command with a first-order lag */
    F_AIR   = 1 << 5, /* drag, cabin airflow and the cooling-fan push */
    F_DELAY = 1 << 6, /* readings are old */
    F_NOISE = 1 << 7, /* readings are wrong */
    F_COUNT = 8,
    F_ALL   = 0xff
};

typedef struct {
    /* body */
    double mass, inertia[3], com[3], half_size;
    /* propulsion */
    double module_thrust, lag;
    /* air */
    double air_density, drag_cd, drag_area, airflow_min, airflow_max, cooling_push;
    /* contact */
    double wall_k, wall_c, wall_mu, room[3];
    /* sensing */
    double delay;                 /* seconds, rounded to whole control ticks */
    double pos_sigma, pos_white, pos_tau, vel_sigma;
    double att_sigma, att_white, att_tau, gyro_sigma;
    /* task */
    double tick, time_limit, hold_time;
    double tol_pos, tol_cos, tol_speed, tol_spin, bump_speed;
    double start[3], start_jitter;
    double goal[2][3], aim[2][3];
} params;

enum { N_PARAMS = sizeof(params) / sizeof(double), N_GOALS = 2 };

void params_default(params *p);
/* Name of the i-th double in params, or NULL past the end. */
const char *params_name(int i);

/* Position and velocity of the centre of mass; spin in the robot frame. */
typedef struct {
    vec3 p, v;
    quat q;
    vec3 w;
    double wrench[6]; /* delivered force then torque, robot frame */
} state;

enum { STATE_N = 19 };

/* The forces acting for one control tick. */
typedef struct {
    double target[6];   /* wrench the nozzles are heading for */
    vec3 airflow;       /* room frame */
    unsigned features;
} forcing;

void rhs(const params *p, const forcing *f, const state *s, double ds[STATE_N]);
void step_rk4(const params *p, const forcing *f, state *s, double h);
void step_euler(const params *p, const forcing *f, state *s, double h);
/* Force and robot-frame torque from the walls. Returns the fastest approach speed among
 * touching corners, 0 if none touch. */
double wall_contact(const params *p, const state *s, vec3 *force, vec3 *torque);

/* --- nozzle allocation (alloc.c) --- */
enum { N_NOZZLES = 12 };
typedef struct {
    double thrust[N_NOZZLES];
    double wrench[6]; /* what those thrusts produce */
    double scale;     /* 1 = delivered in full, <1 = saturated and scaled down */
} allocation;
void allocate(const params *p, const double want[6], allocation *out);

/* --- one run (world.c) --- */
typedef struct { vec3 pos, vel; quat att; vec3 spin; } reading;

typedef enum { RUNNING, PASSED, OUT_OF_TIME, HARD_BUMP, BLEW_UP } outcome;

enum { MAX_DELAY = 16 };
typedef struct {
    params p;
    unsigned features;
    uint64_t seed;
    state s;
    vec3 airflow;
    vec3 pos_bias, att_bias;
    reading past[MAX_DELAY + 1];
    int tick, leg, held, hold_ticks, touching;
    outcome result;
    uint64_t hash; /* chained over every tick's state */
    double hardest_bump, last_scale;
} world;

void world_init(world *w, const params *p, unsigned features, uint64_t seed);
reading world_sense(world *w);
/* Advance one control tick under a push and turn command. */
void world_step(world *w, const double command[6]);
vec3 world_goal(const world *w);
vec3 world_aim(const world *w);

/* --- small maths --- */
vec3 v3(double x, double y, double z);
vec3 add(vec3 a, vec3 b);
vec3 sub(vec3 a, vec3 b);
vec3 scale(vec3 a, double k);
double dot(vec3 a, vec3 b);
vec3 cross(vec3 a, vec3 b);
double norm(vec3 a);
vec3 rotate(quat q, vec3 v);     /* robot frame to room frame */
vec3 unrotate(quat q, vec3 v);   /* room frame to robot frame */
quat qmul(quat a, quat b);
quat qnormal(quat q);
quat small_turn(vec3 angle);

double noise_normal(uint64_t seed, uint64_t tick, uint64_t channel);
double noise_uniform(uint64_t seed, uint64_t tick, uint64_t channel);

#endif
