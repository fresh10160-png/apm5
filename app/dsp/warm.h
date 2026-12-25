/* SPDX-License-Identifier: MPL-2.0 */
/* A soft curve for all that lies below three and a half kilohertz, as on tape: the quiet comes closer to the loud, and a bass gets the overtones that a small
 * loudspeaker can play. It never flattens a peak: past the bend it goes on at four tenths of the slope. What lies above passes untouched, so hats stay clean and
 * nothing folds back. */
#pragma once
typedef struct { float z[2]; } warm_t;
static inline void warm_run(warm_t *w, float *l, float *r, uint32_t n, float g)      /* g: where it bends, one over the level */
{
    float a = w->z[0], b = w->z[1], k = 0.2484f * g * g;
    uint32_t i;
    for (i = 0; i < n; i++) {
        float s, t;
        a += (l[i] - a) * 0.393f; b += (r[i] - b) * 0.393f;
        s = k * a * a; t = k * b * b;
        l[i] -= 0.596f * a * s / (1.0f + s); r[i] -= 0.596f * b * t / (1.0f + t);
    }
    w->z[0] = a; w->z[1] = b;
}
