#include "sim.h"

#include <math.h>

vec3 v3(double x, double y, double z) { vec3 v = { x, y, z }; return v; }
vec3 add(vec3 a, vec3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
vec3 sub(vec3 a, vec3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
vec3 scale(vec3 a, double k) { return v3(a.x * k, a.y * k, a.z * k); }
double dot(vec3 a, vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
double norm(vec3 a) { return sqrt(dot(a, a)); }
vec3 cross(vec3 a, vec3 b)
{
    return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

/* v + 2w(u x v) + 2u x (u x v), valid for unit q */
vec3 rotate(quat q, vec3 v)
{
    vec3 u = { q.x, q.y, q.z };
    vec3 t = scale(cross(u, v), 2.0);
    return add(add(v, scale(t, q.w)), cross(u, t));
}

vec3 unrotate(quat q, vec3 v)
{
    quat c = { q.w, -q.x, -q.y, -q.z };
    return rotate(c, v);
}

quat qmul(quat a, quat b)
{
    quat r = {
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
    };
    return r;
}

quat qnormal(quat q)
{
    double n = sqrt(q.w * q.w + q.x * q.x + q.y * q.y + q.z * q.z);
    quat r = { q.w / n, q.x / n, q.y / n, q.z / n };
    return r;
}

quat small_turn(vec3 angle)
{
    quat q = { 1.0, angle.x * 0.5, angle.y * 0.5, angle.z * 0.5 };
    return qnormal(q);
}

/* Counter-based noise: the value depends only on (seed, tick, channel), so switching one
 * feature on or off does not shift the random numbers seen by the others. */
static uint64_t mix(uint64_t z)
{
    z += 0x9e3779b97f4a7c15u;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9u;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebu;
    return z ^ (z >> 31);
}

static double unit(uint64_t bits) { return (double)(bits >> 11) * 0x1p-53; }

double noise_uniform(uint64_t seed, uint64_t tick, uint64_t channel)
{
    return unit(mix(mix(mix(seed) ^ tick) ^ channel));
}

/* Sum of twelve uniforms: mean 0, variance 1, bounded at +-6, and no log or cos. */
double noise_normal(uint64_t seed, uint64_t tick, uint64_t channel)
{
    uint64_t z = mix(mix(mix(seed) ^ tick) ^ channel);
    double sum = -6.0;
    for (int i = 0; i < 12; i++) sum += unit(z = mix(z));
    return sum;
}
