/* SPDX-License-Identifier: MPL-2.0 */
/* The way out: the mix with room above it, and a limiter that sees a peak 32 samples before it comes and is down by then.
 * It turns the level, never the wave, so what it does is not heard as distortion; in the factory patterns it hardly has work. */
#pragma once
#include <stdint.h>
#define OUT_D 32u
#define OUT_TOP 0.84f
#define OUT_HOLD 1540u                   /* 35 ms: a held bass, down to 29 Hz, keeps one level and is not turned down and up again with every wave */
typedef struct { float dl[2][OUT_D], pk[2], g, aim; uint32_t at, hold; } out_t;
static inline void out_run(out_t *o, float *l, float *r, uint32_t n, float room)
{
    uint32_t i;
    if (o->g == 0.0f) o->g = o->aim = 1.0f;
    for (i = 0; i < n; i++) {
        float L = l[i] * room, R = r[i] * room, a = L < 0.0f ? -L : L, b = R < 0.0f ? -R : R, g;
        if (b > a) a = b;
        if (a > o->pk[0]) o->pk[0] = a;
        g = o->pk[0] > o->pk[1] ? o->pk[0] : o->pk[1];                 /* the highest of the last 32 .. 64 */
        g = g > OUT_TOP ? OUT_TOP / g : 1.0f;
        if (g < o->aim * 1.06f) o->hold = OUT_HOLD;                    /* as loud as before, within half a decibel: stay */
        if (g < o->aim) o->aim = g;                                    /* down at once, back in a tenth of a second ... */
        else if (o->hold) o->hold--;
        else o->aim += (g - o->aim) * 0.00020f;
        o->g += (o->aim - o->g) * 0.14f;                               /* ... and both without a corner */
        l[i] = o->dl[0][o->at] * o->g; r[i] = o->dl[1][o->at] * o->g; o->dl[0][o->at] = L; o->dl[1][o->at] = R;
        if (++o->at == OUT_D) { o->at = 0; o->pk[1] = o->pk[0]; o->pk[0] = 0.0f; }
        l[i] = l[i] > 0.98f ? 0.98f : l[i] < -0.98f ? -0.98f : l[i]; r[i] = r[i] > 0.98f ? 0.98f : r[i] < -0.98f ? -0.98f : r[i];
    }
}
