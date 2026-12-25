/* SPDX-License-Identifier: MPL-2.0 */
#include "hb.h"
static const float HBC[7] = {0.313747f, -0.093636f, 0.044764f, -0.022360f, 0.010385f, -0.004099f, 0.001199f};
void hb_up(float *h, const float *x, uint32_t n, float *o, float *t)      /* n in, 2 n out; h: HB_UP floats that stay; t: room for HB_UP + n */
{
    uint32_t i;
    for (i = 0; i < HB_UP; i++) t[i] = h[i];
    for (i = 0; i < n; i++) t[i + HB_UP] = x[i];
    for (i = 0; i < HB_UP; i++) h[i] = t[i + n];
    for (i = 0; i < n; i++) {
        const float *q = t + i;
        o[2u * i] = 2.0f * (HBC[0] * (q[6] + q[7]) + HBC[1] * (q[5] + q[8]) + HBC[2] * (q[4] + q[9]) + HBC[3] * (q[3] + q[10]) + HBC[4] * (q[2] + q[11]) + HBC[5] * (q[1] + q[12]) + HBC[6] * (q[0] + q[13]));
        o[2u * i + 1u] = q[7];
    }
}
void hb_down(float *h, const float *x, uint32_t n, float *o, float *t)    /* 2 n in, n out (o may be x); h: HB_DN floats that stay; t: room for HB_DN + 2 n */
{
    uint32_t i;
    for (i = 0; i < HB_DN; i++) t[i] = h[i];
    for (i = 0; i < 2u * n; i++) t[i + HB_DN] = x[i];
    for (i = 0; i < HB_DN; i++) h[i] = t[i + 2u * n];
    for (i = 0; i < n; i++) {
        const float *q = t + 2u * i;
        o[i] = 0.5f * q[13] + HBC[0] * (q[12] + q[14]) + HBC[1] * (q[10] + q[16]) + HBC[2] * (q[8] + q[18]) + HBC[3] * (q[6] + q[20]) + HBC[4] * (q[4] + q[22]) + HBC[5] * (q[2] + q[24]) + HBC[6] * (q[0] + q[26]);
    }
}
