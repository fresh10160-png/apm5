/* SPDX-License-Identifier: MPL-2.0 */
/* Space. A small room round all that is not bass: six early walls, four lines that go on for three quarters of a second. And the synthesizer, one point by
 * nature, spread to both sides: what is added on the left is taken away on the right, so one loudspeaker has the plain sound back. */
#pragma once
#define RM_N 2048u
static int16_t RMM[6][RM_N] PLAT_POOL;
static struct { uint32_t w; float lo, up, dm[4], slo, ph; } rm;
static void room_tick(const float *syn, float *ol, float *or_, uint32_t n, float amt, float wide)
{
    static const uint16_t LEN[4] = {1187, 1433, 1697, 1979};
    static const float G[4] = {0.7804f, 0.7412f, 0.7014f, 0.6612f};     /* 60 dB in .75 s, halved by the matrix below */
    uint32_t i, k;
    float off, d;
    rm.ph += 0.37f * (float)n / SR; if (rm.ph >= 1.0f) rm.ph -= 1.0f;
    off = 430.0f + 70.0f * fm_sin_turns(rm.ph); k = (uint32_t)off; d = off - (float)k;
    for (i = 0; i < n; i++) {
        const uint32_t w = rm.w, m = RM_N - 1u;
        const int16_t *e = RMM[0], *y = RMM[5];
        float x = 0.5f * (ol[i] + or_[i]), a[4], s, l, r, z;
        uint32_t j;
        rm.lo += 0.031f * (x - rm.lo); rm.up += 0.60f * (x - rm.lo - rm.up); x = rm.up;                                /* from 220 Hz to 6 kHz */
        RMM[0][w & m] = f2s(x * 0.5f);
        l = 0.62f * (float)e[(w - 397u) & m] + 0.46f * (float)e[(w - 883u) & m] - 0.36f * (float)e[(w - 1427u) & m];
        r = 0.62f * (float)e[(w - 521u) & m] - 0.46f * (float)e[(w - 743u) & m] + 0.36f * (float)e[(w - 1663u) & m];
        for (j = 0; j < 4u; j++) { float v = (float)RMM[1u + j][(w - LEN[j]) & m]; rm.dm[j] += 0.55f * (v - rm.dm[j]); a[j] = rm.dm[j] * G[j]; }
        l += 0.8f * (a[0] - a[2]); r += 0.8f * (a[1] - a[3]);
        s = 0.5f * (a[0] + a[1] + a[2] + a[3]);
        z = x * 11000.0f;
        for (j = 0; j < 4u; j++) { float v = a[j] - s + (j & 1u ? -z : z); RMM[1u + j][w & m] = (int16_t)(int32_t)fm_clampf(v, -32000.0f, 32000.0f); }
        rm.slo += 0.040f * (syn[i] - rm.slo); RMM[5][w & m] = f2s((syn[i] - rm.slo) * 0.5f);
        z = (float)y[(w - k) & m]; z += d * ((float)y[(w - k - 1u) & m] - z); z *= wide * (2.0f / 32768.0f);
        l *= amt * (2.0f / 32768.0f); r *= amt * (2.0f / 32768.0f);
        ol[i] += l + z; or_[i] += r - z;
        rm.w = w + 1u;
    }
}
