/* Guess why a flight failed from what the program saw and what it commanded. */
#ifndef DRIFTROOM_DIAGNOSE_H
#define DRIFTROOM_DIAGNOSE_H

#include "../core/sim.h"

/* Running sums for fitting command = a * error - b * rate by least squares. */
typedef struct { double ee, er, rr, ce, cr, cc; int n; } fit;

typedef struct {
    fit push_robot, push_room; /* ticks with the robot turned by 30 degrees or more */
    fit push_all, turn;
    int ticks, limited, strong_turn, huge_turn, near_moving, near_braking, idle_after_arrival, after_arrival;
    double closest[N_GOALS], best_aim[N_GOALS], pass_speed, pushed, max_spin, last_distance;
    int arrived;
} evidence;

typedef struct { const char *code; double value; } finding;
enum { MAX_FINDINGS = 4 };

void evidence_add(evidence *e, const world *w, const reading *seen, const double command[6]);
/* Most likely cause first. Returns how many were written. */
int diagnose(const evidence *e, const world *w, finding out[MAX_FINDINGS]);

#endif
