/* SPDX-License-Identifier: MPL-2.0 */
/* For the FM-1's own small loudspeaker, when nothing is in the headphone jack: what lies below its reach is taken out, so that the
 * cone does not rattle, and heard instead by overtones made from it (the ear fills in the note under them); then a limiter. */
#pragma once
static const float SPK_C[5][5] = {{0.96975076f, -1.93950153f, 0.96975076f, -1.95694826f, 0.95748914f}, {1.00000000f, -2.00000000f, 1.00000000f, -1.98162171f, 0.98216941f},       /* high-pass, 24 dB at 165 Hz */
    {0.00014419f, 0.00028837f, 0.00014419f, -1.96574975f, 0.96632649f}, {0.98104035f, -1.96208070f, 0.98104035f, -1.96172120f, 0.96244020f}, {0.00551890f, 0.01103779f, 0.00551890f, -1.77913052f, 0.80120610f}};                      /* the bass itself; its overtones, 190 .. 1100 Hz */
#define SPK_D 32u
static struct { float z[5][2], dl[SPK_D], pk[2], g, mix; uint32_t at, hold; } spk;      /* the limiter looks 32 samples ahead: it is down before a peak comes, nothing is cut off */
static inline float spk_bq(float x, const float *c, float *z) { float y = c[0] * x + z[0]; z[0] = c[1] * x - c[3] * y + z[1]; z[1] = c[2] * x - c[4] * y; return y; }
static void spk_run(float *l, float *r, uint32_t n, int on)      /* one loudspeaker: both sides get the same */
{
    uint32_t i;
    float m = spk.mix, to = on ? 1.0f : 0.0f;
    if (m == 0.0f) { spk.g = 1.0f; if (!on) return; }
    for (i = 0; i < n; i++) {
        float x = 0.5f * (l[i] + r[i]), h = spk_bq(x, SPK_C[2], spk.z[0]) * 2.2f, a, g;
        h = h > 1.0f ? 1.0f : h < -1.0f ? -1.0f : h;
        h = 1.5f * h - 0.5f * h * h * h + 1.1f * (h < 0.0f ? -h : h);
        h = spk_bq(spk_bq(h, SPK_C[3], spk.z[1]), SPK_C[4], spk.z[2]) * 0.34f;
        x = (spk_bq(spk_bq(x, SPK_C[0], spk.z[3]), SPK_C[1], spk.z[4]) + h) * 1.25f;
        a = x < 0.0f ? -x : x;
        if (a > spk.pk[0]) spk.pk[0] = a;
        g = spk.pk[0] > spk.pk[1] ? spk.pk[0] : spk.pk[1];                /* the highest of the last 32 .. 64 */
        g = g > 0.80f ? 0.80f / g : 1.0f;
        if (g < spk.g * 1.06f) spk.hold = 1540u;                          /* 35 ms at one level, as in out.h */
        if (g < spk.g) spk.g += (g - spk.g) * 0.12f; else if (spk.hold) spk.hold--; else spk.g += (g - spk.g) * 0.00018f;
        a = spk.dl[spk.at] * spk.g; spk.dl[spk.at] = x;
        if (++spk.at == SPK_D) { spk.at = 0; spk.pk[1] = spk.pk[0]; spk.pk[0] = 0.0f; }
        a = a > 0.86f ? 0.86f : a < -0.86f ? -0.86f : a;
        m += (to - m) * 0.002f;
        l[i] += (a - l[i]) * m; r[i] += (a - r[i]) * m;
    }
    spk.mix = !on && m < 0.001f ? 0.0f : m;
}
