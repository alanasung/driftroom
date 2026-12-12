/* Turn a wanted force and torque into twelve nozzle thrusts.
 *
 * Nozzles only blow outwards, so every thrust must be >= 0. Among the thrusts that produce
 * the wanted wrench we take the one with the smallest sum of squares:
 *
 *     minimise |u|^2 / 2   subject to   M u = W,  u >= 0
 *
 * Its optimality conditions say u = max(0, M' y) for some y in R^6, so the twelve-variable
 * problem becomes six equations M max(0, M' y) = W. The left side is the gradient of a
 * convex, piecewise quadratic function of y, and Newton's method with a line search solves
 * it in a few steps.
 */
#include "sim.h"

#include <math.h>
#include <string.h>

#define IN 0.0254
/* Outlet position (inches) and the direction the air leaves. Rows 0-5 are fed by the fan on
 * the +y side, rows 6-11 by the fan on the -y side. Source: docs/parameters.md. */
static const double NOZZLE[N_NOZZLES][6] = {
    {  6.00,  4.01, -1.56,  1, 0, 0 }, { -6.00,  4.01,  1.56, -1, 0, 0 },
    {  2.83,  6.00,  2.83,  0, 1, 0 }, { -2.83,  6.00, -2.83,  0, 1, 0 },
    { -2.66,  4.01,  6.00,  0, 0, 1 }, {  2.66,  4.01, -6.00,  0, 0, -1 },
    { -6.00, -4.01, -1.56, -1, 0, 0 }, {  6.00, -4.01,  1.56,  1, 0, 0 },
    { -2.83, -6.00,  2.83,  0, -1, 0 }, {  2.83, -6.00, -2.83,  0, -1, 0 },
    {  2.66, -4.01,  6.00,  0, 0, 1 }, { -2.66, -4.01, -6.00,  0, 0, -1 },
};

static void build(const params *p, double M[6][N_NOZZLES])
{
    for (int i = 0; i < N_NOZZLES; i++) {
        const double *n = NOZZLE[i];
        vec3 arm = { n[0] * IN - p->com[0], n[1] * IN - p->com[1], n[2] * IN - p->com[2] };
        vec3 push = { -n[3], -n[4], -n[5] }; /* the robot is pushed against the jet */
        vec3 t = cross(arm, push);
        double col[6] = { push.x, push.y, push.z, t.x, t.y, t.z };
        for (int r = 0; r < 6; r++) M[r][i] = col[r];
    }
}

/* Solve the symmetric positive definite system A x = b in place (Cholesky). */
static void solve6(double A[6][6], double b[6])
{
    for (int j = 0; j < 6; j++) {
        for (int k = 0; k < j; k++) A[j][j] -= A[j][k] * A[j][k];
        A[j][j] = sqrt(A[j][j]);
        for (int i = j + 1; i < 6; i++) {
            for (int k = 0; k < j; k++) A[i][j] -= A[i][k] * A[j][k];
            A[i][j] /= A[j][j];
        }
    }
    for (int i = 0; i < 6; i++) {
        for (int k = 0; k < i; k++) b[i] -= A[i][k] * b[k];
        b[i] /= A[i][i];
    }
    for (int i = 5; i >= 0; i--) {
        for (int k = i + 1; k < 6; k++) b[i] -= A[k][i] * b[k];
        b[i] /= A[i][i];
    }
}

/* Thrusts for multiplier y; returns the convex function Newton is minimising. */
static double evaluate(double M[6][N_NOZZLES], const double W[6], const double y[6],
                       double u[N_NOZZLES], double residual[6])
{
    double value = 0;
    for (int r = 0; r < 6; r++) { residual[r] = -W[r]; value -= W[r] * y[r]; }
    for (int i = 0; i < N_NOZZLES; i++) {
        double t = 0;
        for (int r = 0; r < 6; r++) t += M[r][i] * y[r];
        u[i] = t > 0 ? t : 0;
        value += 0.5 * u[i] * u[i];
        for (int r = 0; r < 6; r++) residual[r] += M[r][i] * u[i];
    }
    return value;
}

void allocate(const params *p, const double want[6], allocation *out)
{
    memset(out, 0, sizeof *out);
    out->scale = 1.0;
    double size = 0, W[6], M[6][N_NOZZLES];
    for (int r = 0; r < 6; r++) size = fmax(size, fabs(want[r]));
    if (size < 1e-12) return;
    for (int r = 0; r < 6; r++) W[r] = want[r] / size; /* the solution scales with W */
    build(p, M);

    double y[6] = { 0 }, u[N_NOZZLES], res[6];
    double value = evaluate(M, W, y, u, res);
    for (int iter = 0; iter < 60; iter++) {
        double worst = 0;
        for (int r = 0; r < 6; r++) worst = fmax(worst, fabs(res[r]));
        if (worst < 1e-12) break;
        double A[6][6] = { { 0 } }, d[6];
        for (int i = 0; i < N_NOZZLES; i++) {
            if (iter > 0 && u[i] <= 0) continue; /* first step: treat every nozzle as open */
            for (int r = 0; r < 6; r++)
                for (int c = 0; c < 6; c++) A[r][c] += M[r][i] * M[c][i];
        }
        for (int r = 0; r < 6; r++) { A[r][r] += 1e-9; d[r] = -res[r]; }
        solve6(A, d);
        double slope = 0;
        for (int r = 0; r < 6; r++) slope += res[r] * d[r];
        for (double step = 1.0; ; step *= 0.5) {
            double trial[6];
            for (int r = 0; r < 6; r++) trial[r] = y[r] + step * d[r];
            double v = evaluate(M, W, trial, u, res);
            if (v <= value + 1e-4 * step * slope || step < 1e-10) {
                memcpy(y, trial, sizeof y);
                value = v;
                break;
            }
        }
    }

    /* Each fan can only supply so much thrust at once. If either module is over its budget,
     * shrink the whole wrench so that its direction is kept. */
    double module[2] = { 0, 0 };
    for (int i = 0; i < N_NOZZLES; i++) module[i / 6] += u[i] * size;
    double most = fmax(module[0], module[1]);
    if (most > p->module_thrust) out->scale = p->module_thrust / most;
    for (int i = 0; i < N_NOZZLES; i++) {
        out->thrust[i] = u[i] * size * out->scale;
        for (int r = 0; r < 6; r++) out->wrench[r] += M[r][i] * out->thrust[i];
    }
}
