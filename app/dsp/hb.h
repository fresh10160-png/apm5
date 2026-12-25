/* SPDX-License-Identifier: MPL-2.0 */
/* Twice the rate and back: a half-band of 27 taps, flat to 17 kHz, 62 dB down from 28 kHz on. What a curve bends is bent up there,
 * and what it adds over the top is taken off before it can fold down into the treble. */
#pragma once
#include <stdint.h>
#define HB_UP 13u
#define HB_DN 26u
void hb_up(float *h, const float *x, uint32_t n, float *o, float *t);        /* n in, 2 n out; h: HB_UP floats that stay; t: room for HB_UP + n */
void hb_down(float *h, const float *x, uint32_t n, float *o, float *t);      /* 2 n in, n out (o may be x); h: HB_DN floats that stay; t: room for HB_DN + 2 n */
