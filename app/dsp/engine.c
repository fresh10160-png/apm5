/* SPDX-License-Identifier: MPL-2.0 */
/* The sound: oscillators, filter, envelopes, distortion, effects, and the sequencer that plays them. See engine.h.
 * What Yamaha documents (structure, ranges, tables, the sequencer's rules) is followed; the curves it does not give
 * (envelope times, the cutoff in Hz, LFO speeds) are ours and gathered in "curves" below, to be tuned by ear. */
#include "hb.h"
#include "engine.h"
#include "out.h"
#include "spk.h"
#include "plat.h"
#include "fastmath.h"
#include "drums.h"

pat_t P, P_next;
volatile uint8_t eng_next_ready, eng_roll_n, eng_clock_out, eng_rec_on, eng_rec_track, eng_feg_rec, eng_lead, eng_fresh;
volatile int8_t eng_pitch;
eng_ov_t eng_ov;
volatile uint32_t eng_loaded;
eng_view_t EV;
int16_t eng_scope[128];
int (*volatile eng_cpu2_run)(void (*)(uint32_t), uint32_t);
int (*volatile eng_cpu2_wait)(void);

/* ------------------------------------------------------------------ curves --- */
#define DT (CT / SR)
static inline float cutoff_hz(float c) { return 18.0f * fm_exp2f(c * (10.0f / 127.0f)); }          /* 18 Hz .. 18 kHz */
/* times fitted to how Yamaha's own AN1x voices are set: their kicks decay at 45, toms at 60, bells at 99 */
static inline float atk_s(float v) { return v < 0.5f ? 0.0f : 0.001f * fm_exp2f(v * (1.0f / 9.2f)); }   /* .. 14 s */
static inline float dec_s(float v) { return 0.024f * fm_exp2f(v * (1.0f / 12.9f)); }                /* 24 ms .. 22 s, to -60 dB */
static inline float porta_s(float v) { return 0.004f * fm_exp2f(v * (9.6f / 127.0f)); }
static float lfo_hz(float v)             /* 0..255: their vibratos sit at 84..92 (5.5 Hz), slow pulse widths at 33 (1.5 Hz) */
{
    v = fm_clampf(v, 0.0f, 255.0f) + 1.0f;
    return 5.5f * fm_exp2f(1.3f * fm_log2f(v * (1.0f / 88.0f)));
}
static float fx_hz(float v)              /* 0..127, table #1 */
{
    float x = v * (1.0f / 8.0f);
    static const float T[17] = {0.0f, 0.33f, 0.67f, 1.0f, 1.34f, 1.68f, 2.01f, 2.35f, 2.69f, 3.36f, 4.37f, 5.72f, 8.41f,
                                12.1f, 17.5f, 27.5f, 39.7f};
    int32_t i = (int32_t)x;
    if (i > 15) i = 15;
    return T[i] + (T[i + 1] - T[i]) * (x - (float)i);
}
static inline float table2_hz(int32_t i) { return 20.0f * fm_exp2f((float)i / 6.0f); }

/* ------------------------------------------------------------------- state --- */
typedef struct { uint8_t st; float l; } eg_t;
typedef struct { uint32_t ph, phf; float sh, sh0; } lfo_t;   /* phf: a little faster (the PWM's "LFO2 fast") */
typedef struct {
    uint8_t on, held, note, uni;         /* sounding, key down, its note, its place in a unison (0..3) */
    float vel, pitch, target, age, rndk;   /* rndk: the note's random number, for the matrix */
    uint32_t p1[7], pm, p2, q1, q2;      /* phases: VCO1 (the multi-saw's), the sync master, VCO2; the second saws' last */
    uint32_t z1[2], z2[2];               /* VCO1's and VCO2's phase in the last two samples: the waves come out two samples late */
    float b1[CT + 4], b2[CT + 4];        /* band-limited steps reach 4 samples: the last 4 carry over */
    float e1a, e1b, e2a, e2b;            /* the edge filters */
    float x1, x2, hp;                    /* the brightening FIR, the high-pass */
    float s[4], s5, last;                /* the filter's states; the feedback */
    float g, amp, d1, d2;                /* where the last tick's ramps ended */
    eg_t peg, feg, aeg;
    lfo_t l1, l2;
    float l1t;                           /* seconds since the note, for LFO1's delay */
    uint32_t nseed, nph, sub;
    float nval;
} voice_t;
static voice_t V[NV];
static lfo_t gl1, gl2;
static uint32_t seed = 0x1234567u;
static inline uint32_t rnd(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s; }

/* the voice as it plays now: the pattern's, with the Free EG's tracks over it; read by both cores in a tick */
static uint8_t L[E_SIZE];
static struct { float bal, send, pan, vol, fxp; } LP;
static float bend, ctl[116];
static uint32_t ctl_seen[4];             /* controllers that have come in, for the slots that set a value outright */
static uint8_t hold1;

/* smoothed, one step a tick */
static float sm_cut, sm_res, sm_fegd, sm_l1, sm_l2, sm_ring, sm_noise, sm_vol, sm_hpf, sm_fb;

/* the matrix's slots in use (table <1-3>, 0x44..0x70), read once a block */
static struct { uint8_t src, prm; float d; } mx[15];
static uint32_t nmx;

/* ------------------------------------------------------------- oscillators --- */
#define TOF (1.0f / 2147483648.0f)
static inline float saw(uint32_t p) { return (float)(int32_t)(p ^ 0x80000000u) * TOF; }   /* rising, -1..1 */

/* a step of height h, t samples ago (0..1): the difference between a cubic B-spline's step and a plain one, over the four
 * samples around it; b points two samples back, so everything comes out two samples late */
static inline __attribute__((always_inline)) void blep(float *b, float t, float h)
{
    float u = 1.0f - t, t2 = t * t, u2 = u * u, a = u * u2, c = t * t2;
    b[0] += h * t2 * t2 * (1.0f / 24.0f);
    b[1] += h * (0.5f - u * (2.0f / 3.0f) + a * (1.0f / 3.0f) - u2 * u2 * 0.125f);
    b[2] -= h * (0.5f - t * (2.0f / 3.0f) + c * (1.0f / 3.0f) - t2 * t2 * 0.125f);
    b[3] -= h * u2 * u2 * (1.0f / 24.0f);
}

/* two saws, the second d ahead: A saw(p) + B saw(p + d) + C (2 d - 1); wr: where the first wrapped (samples since,
 * else -1), and the phases, when asked */
static void osc_two(uint32_t *ph, uint32_t *qp, const uint32_t *inc, float A, float B, float C, float d0, float d1,
                    float *b, float *wr, uint32_t *pha, const float *dm)
{
    uint32_t p = *ph, q = *qp, i;
    float d = d0, dd = (d1 - d0) * (1.0f / CT);
    for (i = 0; i < CT; i++) {
        uint32_t in = inc[i], qn;
        float s, t;
        p += in;
        s = A * saw(p);
        if (p < in) {
            t = (float)p / (float)in;
            blep(b + i, t, -2.0f * A);
            if (wr) wr[i] = t;
        } else if (wr)
            wr[i] = -1.0f;
        if (pha) pha[i] = p;
        d += dd;
        if (B != 0.0f || C != 0.0f) {
            int32_t adv;
            float dn = dm ? fm_clampf(d + dm[i], C != 0.0f ? 0.03f : -0.47f, C != 0.0f ? 0.97f : 0.47f) : d;
            qn = p + ((uint32_t)(int32_t)(dn * 1073741824.0f) << 2);
            adv = (int32_t)(qn - q);
            if (adv >= 0) {
                if (qn < q) blep(b + i, (float)qn / ((float)adv + 1.0f), -2.0f * B);
            } else if (qn > q)
                blep(b + i, (float)(~qn) / (float)-adv, 2.0f * B);
            q = qn;
            s += B * saw(qn) + C * (2.0f * dn - 1.0f);
        }
        b[i + 2] += s;
    }
    *ph = p;
    *qp = q;
}

static void osc_multi(voice_t *v, uint32_t inc, float mix, float det, float *b)
{
    static const float SP[7] = {0.0f, -0.96f, 1.0f, -0.57f, 0.54f, -0.19f, 0.21f};   /* uneven, so they never line up */
    uint32_t k, i;
    float n = 1.0f / fm_sqrtf(1.0f + 6.0f * mix * mix);
    for (k = 0; k < 7u; k++) {
        float a = k ? mix * n : n;
        uint32_t p = v->p1[k], in = (uint32_t)((float)inc * (1.0f + SP[k] * det));
        float r = 1.0f / (float)in;
        if (k && mix < 0.004f) break;
        for (i = 0; i < CT; i++) {
            p += in;
            if (p < in) blep(b + i, (float)p * r, -2.0f * a);
            b[i + 2] += a * saw(p);
        }
        v->p1[k] = p;
    }
}

/* VCO1 with its slave reset by a master: its own (wr 0) or VCO2 (wr: its wraps; pm2: its phase) */
enum { W_SAW, W_PULSE, W_INNER1, W_INNER2, W_INNER3, W_SQUARE, W_NOISE };
static inline __attribute__((always_inline)) float slave_wave(voice_t *v, uint32_t w, uint32_t p, uint32_t d, float dc, float win)
{
    switch (w) {
    case W_SAW: return 0.5f * (saw(p) + saw(p + d));
    case W_PULSE: return 0.8f * (saw(p) - saw(p + d) + dc);
    case W_INNER1: return win * saw(p + d);                       /* the slave inside a window the master draws: */
    case W_INNER2: return win * fm_sin_turns((float)p * (0.5f * TOF));   /* the reset makes no step, a formant is left */
    case W_INNER3: return win * 0.8f * (saw(p) - saw(p + d) + dc);
    case W_SQUARE: { float s = p < 0x80000000u ? 0.8f : -0.8f; return s * (1.0f + 0.6f * dc * saw(p << 1)); }
    default: return v->nval;
    }
}
static void osc_sync(voice_t *v, uint32_t w, const uint32_t *im, const uint32_t *is, float pw, float *b, const float *wr,
                     const uint32_t *pm2)
{
    uint32_t i, p = v->p1[0], pm = v->pm, d;
    float dc = 2.0f * pw - 1.0f;
    if (w == W_SAW || w == W_INNER1) d = (uint32_t)(int32_t)((pw - 0.5f) * 4294967000.0f);
    else d = (uint32_t)(pw * 4294967000.0f);
    for (i = 0; i < CT; i++) {
        uint32_t in = is[i], pn, pre;
        float t = -1.0f, win, v0, v1;
        if (wr) { t = wr[i]; pm = pm2[i]; }
        else { pm += im[i]; if (pm < im[i]) t = (float)pm / (float)im[i]; }
        win = 1.0f - (float)pm * (0.5f * TOF);
        if (w == W_NOISE) {                       /* a short noise, begun again by the master: pitched hiss */
            if (t >= 0.0f) { v->nseed = 0x9E3779B9u; p = 0; }
            pn = p + (in << 3);
            if (pn < p || t >= 0.0f) {
                v0 = v->nval;
                v->nval = (float)(int32_t)rnd(&v->nseed) * TOF;
                blep(b + i, t >= 0.0f ? t : (float)pn / ((float)(in << 3) + 1.0f), v->nval - v0);
            }
            p = pn;
            b[i + 2] += v->nval;
            continue;
        }
        pre = t >= 0.0f ? (uint32_t)((float)in * (1.0f - t)) : in;
        pn = p + pre;
        {                                         /* the slave's own steps on the way (t0: the samples left after) */
            float t0 = t >= 0.0f ? t : 0.0f, r = 1.0f / (float)in, h1 = 0.0f, h2 = 0.0f;
            uint32_t qo = p + d, qn = pn + d;
            float a = t >= 0.0f ? 0.0f : win;
            if (w == W_SAW) { h1 = -1.0f; h2 = -1.0f; }
            else if (w == W_PULSE) { h1 = -1.6f; h2 = 1.6f; }
            else if (w == W_INNER1) h2 = -2.0f * a;
            else if (w == W_INNER3) { h1 = -1.6f * a; h2 = 1.6f * a; }
            else if (w == W_SQUARE) { h1 = 1.6f; h2 = -1.6f; qo = p + 0x80000000u; qn = pn + 0x80000000u; }
            if (pn < p && h1 != 0.0f) blep(b + i, fm_minf((float)pn * r + t0, 1.0f), h1);
            if (qn < qo && h2 != 0.0f) blep(b + i, fm_minf((float)qn * r + t0, 1.0f), h2);
        }
        if (t >= 0.0f) {
            v0 = slave_wave(v, w, pn, d, dc, 0.0f);
            v1 = slave_wave(v, w, 0, d, dc, 1.0f);
            blep(b + i, t, v1 - v0);
            pn = (uint32_t)((float)in * t);
        }
        p = pn;
        b[i + 2] += slave_wave(v, w, p, d, dc, win);
    }
    v->p1[0] = p;
    v->pm = pm;
}

/* the edge: harmonics above f0 x 2^(edge / 16) rounded off, down to a sine at 0; ph: the wave's phase in every sample, z: in the two before,
 * so that the sine bends with FM, vibrato and a new note as the wave itself does */
static void edge(float *o, float e, float f0, float *a, float *b, const uint32_t *ph, uint32_t *z_)
{
    uint32_t i;
    if (e < 126.5f) {
        float fc = f0 * fm_exp2f(0.3f + e * (8.0f / 127.0f)), c, y = *a, z = *b;
        if (fc < 0.45f * SR) {
            c = 1.0f - fm_expf(-6.2831853f * fc / SR);
            for (i = 0; i < CT; i++) {
                y += c * (o[i] - y);
                z += c * (y - z);
                o[i] = z;
            }
            *a = y;
            *b = z;
        }
        if (e < 24.0f) {
            float w = 1.0f - e / 24.0f, k = 1.0f - w;
            for (i = 0; i < CT; i++) o[i] = k * o[i] - w * 0.8f * fm_sin_turns((float)(i < 2u ? z_[i] : ph[i - 2u]) * (0.5f * TOF));
        }
    }
    z_[0] = ph[CT - 2u]; z_[1] = ph[CT - 1u];
}

/* --------------------------------------------------------- envelopes, LFOs --- */
static inline float coef(float tau) { return tau < DT * 0.5f ? 1.0f : 1.0f - fm_expf(-DT / tau); }
static float eg_tick(eg_t *e, float a, float d, float s, float r)
{
    float t;
    switch (e->st) {
    case 1:
        t = atk_s(a);
        e->l += (1.3f - e->l) * coef(t * 0.68f);
        if (e->l >= 1.0f || t == 0.0f) { e->l = 1.0f; e->st = 2; }
        break;
    case 2: e->l += (s - e->l) * coef(dec_s(d) * 0.2f); break;
    case 3:
        e->l -= e->l * coef(dec_s(r) * 0.2f);
        if (e->l < 0.0001f) { e->l = 0.0f; e->st = 0; }
        break;
    default: e->l = 0.0f;
    }
    return e->l;
}
static float peg_tick(eg_t *e, float a, float d)
{
    if (e->st == 1) {
        float t = atk_s(a);
        e->l += (1.3f - e->l) * coef(t * 0.68f);
        if (e->l >= 1.0f || t == 0.0f) { e->l = 1.0f; e->st = 2; }
    } else if (e->st == 2 && d < 126.5f)
        e->l -= e->l * coef(dec_s(d) * 0.2f);
    return e->l;
}
static void lfo_step(lfo_t *l, float hz)
{
    uint32_t in = (uint32_t)(hz * DT * 4294967000.0f), p = l->ph + in;
    if (p < l->ph) {
        l->sh0 = l->sh;
        l->sh = (float)(int32_t)rnd(&seed) * TOF;
    }
    l->ph = p;
    l->phf += in + (in >> 2);
}
/* 21 waves, as Yamaha's manual draws them: sine and triangle (plain, raised by a quarter, all above zero, then the
 * raised two upside down), square (plain, above zero, the same upside down), saw (down, down above zero, up, up above
 * zero), sample and hold (plain, above zero; then in even steps, mostly upwards) */
static float lfo_val(const lfo_t *l, uint32_t w, uint32_t off)
{
    uint32_t p = l->ph + off;
    float x = (float)p * (0.5f * TOF), v;
    if (w < 10u) {
        uint32_t k = w % 5u;
        if (x >= 1.0f) x -= 1.0f;
        if (w < 5u) v = fm_sin_turns(x);
        else v = x < 0.25f ? 4.0f * x : x < 0.75f ? 2.0f - 4.0f * x : 4.0f * x - 4.0f;
        if (k > 2u) v = -v;
        return k == 0u ? v : k & 1u ? 0.25f + 0.75f * v : 0.5f + 0.5f * v;
    }
    if (w < 13u) {
        v = x < 0.5f ? 1.0f : -1.0f;
        return w == 10u ? v : w == 11u ? 0.5f + 0.5f * v : 0.5f - 0.5f * v;
    }
    if (w < 17u) {
        v = w < 15u ? 1.0f - 2.0f * x : 2.0f * x - 1.0f;
        return w & 1u ? v : 0.5f + 0.5f * v;
    }
    v = 0.5f + 0.5f * l->sh;
    if (w == 17u) return l->sh;
    if (w == 18u) return v;
    v = fm_floorf(fm_minf(v, 0.999f) * (w == 19u ? 5.0f : 4.0f));
    return w == 19u ? (v - 1.0f) * (1.0f / 3.0f) : (v + 1.0f) * 0.25f;
}

float eng_lfo_shape(uint32_t w, float x)  /* for the screen */
{
    static const float R8[9] = {0.3f, -0.6f, 0.9f, -0.2f, 0.5f, -0.9f, 0.1f, 0.7f, -0.4f};
    lfo_t l;
    uint32_t i = (uint32_t)(x * 4.0f);
    float f = x * 4.0f - (float)i;
    l.ph = w < 17u ? (uint32_t)(x * 2.0f * 2147483648.0f) << 1 : (uint32_t)(f * 4294967000.0f);
    l.sh0 = R8[i & 7u]; l.sh = R8[(i & 7u) + 1u];
    return lfo_val(&l, w, 0);
}

/* ------------------------------------------------------------------- voice --- */
static inline float s7(uint32_t a) { return (float)L[a] - 64.0f; }
static inline float u7(uint32_t a) { return (float)L[a]; }
static float srcv(uint32_t s, float peg, float feg, float l1, float l2)   /* fixed, PEG, FEG, LFO1, LFO2 */
{
    return s == 1u ? peg : s == 2u ? feg : s == 3u ? l1 : s == 4u ? l2 : 1.0f;
}

/* one tick of one voice, added to out */
static void voice_tick(voice_t *v, float *out)
{
    float m[47], peg, feg, aeg, l1, l2, lv1, lv2, lvf, lva, dly, semis, pt, p1, p2, f1, f2, amp, fc, g, gi, k, x;
    float wr[CT], o1[CT], o2[CT], mixb[CT], pw1, pw2, lev1, lev2, lring, lnoise, fbk, a0, da, hpc;
    uint32_t inc1[CT], inc2[CT], pha1[CT], pha2[CT], i, w1 = L[E_WAVE1], w2 = L[E_WAVE2], sync = L[E_SYNC], as = L[E_LFO_ASSIGN], in1, in2;
    lfo_t *a, *b;
    float kt = ((float)v->note - 60.0f) * (1.0f / 60.0f);
    /* the control matrix: what each slot adds to (or scales) its parameter by */
    for (i = 0; i < 47u; i++) m[i] = 0.0f;
    for (i = 0; i < nmx; i++) {
        uint32_t s = mx[i].src;
        float c = s == 99u ? v->vel : s == 98u ? kt : s == 100u ? v->rndk : ctl[s];
        if (mx[i].prm < 47u) m[mx[i].prm] += c * mx[i].d;
    }
#define MUL(j) fm_clampf(1.0f + m[j] * (1.0f / 64.0f), 0.0f, 2.0f)
    /* LFOs: the voice's own when keys reset them, else the common ones */
    if (L[E_LFO_RESET]) {
        lfo_step(&v->l1, lfo_hz((float)get2(L + E_LFO1_SPD) + 2.0f * m[7]));
        lfo_step(&v->l2, lfo_hz((float)get2(L + E_LFO2_SPD) + 2.0f * m[9]));
        a = &v->l1; b = &v->l2;
    } else { a = &gl1; b = &gl2; }
    v->l1t += DT;
    dly = u7(E_LFO1_DELAY) + m[8];
    dly = dly < 0.5f ? 1.0f : fm_clampf(v->l1t / dec_s(dly * 0.8f) - 0.5f, 0.0f, 1.0f);
    l1 = lfo_val(a, L[E_LFO1_WAVE], 0) * dly;
    l2 = lfo_val(b, L[E_LFO2_WAVE], 0);
    lv1 = as & 8u ? l2 : l1;
    lv2 = as & 4u ? l2 : l1;
    lva = as & 2u ? l2 : l1;
    lvf = as & 1u ? l2 : l1;
    /* envelopes (a matrix value makes an EG faster) */
    peg = peg_tick(&v->peg, u7(E_PEG_ATK) - m[46], u7(E_PEG_DEC) - m[4]);
    feg = eg_tick(&v->feg, u7(E_FA) - m[29], u7(E_FD) - m[30], fm_clampf((u7(E_FS) + m[31]) / 127.0f, 0.0f, 1.0f), u7(E_FR) - m[32]);
    aeg = eg_tick(&v->aeg, u7(E_AA) - m[38], u7(E_AD) - m[39], fm_clampf((u7(E_AS) + m[40]) / 127.0f, 0.0f, 1.0f), u7(E_AR) - m[41]);
    if (!v->aeg.st) { v->on = 0; v->amp = 0.0f; v->last = 0.0f; return; }
    /* pitch */
    x = u7(E_PORTA) + m[6];
    if (x > 0.5f) v->pitch += (v->target - v->pitch) * coef(porta_s(x) * 0.35f);
    else v->pitch = v->target;
    semis = v->pitch + 12.0f * (float)((int32_t)L[E_OCT] - 64) + m[1];
    semis += bend >= 0.0f ? bend * (s7(E_PBUP) + m[2]) : -bend * (s7(E_PBDN) + m[3]);
    if (P.uni) {
        static const float U[4] = {-1.0f, 1.0f, -0.38f, 0.42f};
        semis += U[v->uni & 3u] * (float)P.uni_det * 0.011f;
    }
    pt = peg * s7(E_PEG_DEPTH) * MUL(5);
#define PMD(adr, j) ({ float q_ = ((float)get2(L + (adr)) - 128.0f + m[j] * 2.0f) * (1.0f / 127.0f), q2_ = q_ * fm_fabsf(q_); \
                       96.0f * q2_ * 1.0f; })
    p1 = semis + s7(E_COARSE1) + m[13] + (s7(E_FINE1) + m[14]) * 0.01f + (L[E_PEG_SW] & 1u ? pt : 0.0f);
    p2 = semis + s7(E_COARSE2) + m[19] + (s7(E_FINE2) + m[20]) * 0.01f + (L[E_PEG_SW] & 2u ? pt : 0.0f) + PMD(E_PMD2, 24) * lv2;
    f1 = PMD(E_PMD1, 18) * lv1;          /* VCO1's vibrato: with its own sync, to the master, the slave or both */
    in2 = (uint32_t)(fm_minf(440.0f * fm_exp2f((p2 - 69.0f) * (1.0f / 12.0f)), 18000.0f) * (4294967296.0f / SR));
    for (i = 0; i < CT; i++) inc2[i] = in2;
    for (i = 4; i < CT + 4; i++) v->b1[i] = v->b2[i] = 0.0f;
    /* pulse widths */
#define PWSRC(s, peg_, oth) ((s) == 5u ? lfo_val(b, L[E_LFO2_WAVE], 0xD5555555u) : \
                             (s) == 6u ? lfo_val(b, L[E_LFO2_WAVE], b->phf - b->ph) : (s) == 7u ? 0.0f : srcv((s), peg, feg, l1, l2))
    pw1 = fm_clampf((u7(E_PW1) + m[16]) * (1.0f / 128.0f) + s7(E_PWMD1) * MUL(17) * (0.46f / 64.0f) * PWSRC(L[E_PWMS1], peg, v->p2), 0.02f, 0.98f);
    pw2 = fm_clampf((u7(E_PW2) + m[22]) * (1.0f / 128.0f) + s7(E_PWMD2) * MUL(23) * (0.46f / 64.0f) * PWSRC(L[E_PWMS2], peg, v->p1[0]), 0.02f, 0.98f);
    /* VCO2 */
    f2 = (float)in2 * (SR / 4294967296.0f);
    if (w2 >= 4u) {                       /* triangle, sine: cross modulation by VCO1's pitch in place of the PWM */
        float xd = s7(E_PWMD2) * MUL(23) * (1.0f / 64.0f) * srcv(L[E_PWMS2] > 4u ? 0u : L[E_PWMS2], peg, feg, l1, l2);
        uint32_t p = v->p2;
        xd = 7.0f * xd * fm_fabsf(xd);
        if (fm_fabsf(xd) > 0.001f) {
            uint32_t q = v->p1[0], qi = (uint32_t)(fm_minf(440.0f * fm_exp2f((p1 - 69.0f) * (1.0f / 12.0f)), 18000.0f) * (4294967296.0f / SR));
            for (i = 0; i < CT; i++) {
                q += qi;
                inc2[i] = in2 + (uint32_t)(int32_t)((float)in2 * fm_clampf(xd * fm_sin_turns((float)q * (0.5f * TOF)), -7.0f, 7.0f) * 0.99f);
            }
        }
        for (i = 0; i < CT; i++) {
            uint32_t pn = p + inc2[i];
            wr[i] = pn < p && (int32_t)inc2[i] > 0 ? (float)pn / (float)inc2[i] : -1.0f;
            p = pn;
            pha2[i] = p;
            if (w2 == 5u) v->b2[i + 2] += fm_sin_turns((float)p * (0.5f * TOF));
            else { float s = saw(p + 0x40000000u); v->b2[i + 2] += 2.0f * fm_fabsf(s) - 1.0f; }
        }
        v->p2 = p;
    } else {
        float A = 0.5f, B = 0.5f, C = 0.0f, d = pw2 - 0.5f;
        if (w2 == 1u) { A = 0.8f; B = -0.8f; C = 0.8f; d = pw2; }
        else if (w2 == 2u) { A = 1.1f; B = -0.4f; }
        else if (w2 == 3u) { A = 0.8f; B = -0.4f; C = 0.4f; d = pw2; }
        const float *dmp = 0;
        float dma[CT];
        if (L[E_PWMS2] == 7u && L[E_PWMD2] != 64u) {   /* by VCO1, foreseen: its pitch, its wave's saw */
            uint32_t q = v->p1[0], qi = (uint32_t)(fm_minf(440.0f * fm_exp2f((p1 - 69.0f) * (1.0f / 12.0f)), 18000.0f) * (4294967296.0f / SR));
            float k7 = s7(E_PWMD2) * MUL(23) * (0.46f / 64.0f);
            for (i = 0; i < CT; i++) { q += qi; dma[i] = k7 * fm_sin_turns((float)q * (0.5f * TOF)); }
            dmp = dma;
        }
        if (fm_fabsf(d - v->d2) > 0.45f) v->d2 = d;
        osc_two(&v->p2, &v->q2, inc2, A, B, C, v->d2, d, v->b2, wr, pha2, dmp);
        v->d2 = d;
    }
    for (i = 0; i < CT; i++) o2[i] = v->b2[i];
    for (i = 0; i < 4u; i++) v->b2[i] = v->b2[CT + i];
    if (w2 < 4u) edge(o2, u7(E_EDGE2) + m[21], f2, &v->e2a, &v->e2b, pha2, v->z2);
    /* VCO1, with FM (exponential, on the pitch) and sync */
    {
        float sp = 0.0f, fd = s7(E_FM_DEPTH) * MUL(12) * (1.0f / 64.0f), ps, pmst;
        uint32_t s2 = L[E_FM_SRC2], algo = sync == 1u ? L[E_FM_ALGO] : 3u, sw = sync == 1u ? L[E_SYNC_SW] : 3u;
        float fmst = 0.0f;                /* FM by a slow source: a shift of the pitch, semitones */
        uint32_t *isl = inc1, imst[CT];
        fd = 96.0f * fd * fm_fabsf(fd) * srcv(L[E_FM_SRC1], peg, feg, l1, l2);
        if (s2 >= 3u && s2 <= 6u) { fmst = fd * (s2 == 3u ? peg : s2 == 4u ? feg : s2 == 5u ? l1 : l2); fd = 0.0f; }
        if (sync) sp = s7(E_SYNC_PITCH) + m[10] + s7(E_SYNC_DEPTH) * MUL(11) * (L[E_SYNC_SRC] ? srcv(L[E_SYNC_SRC], peg, feg, l1, l2) : 0.0f);
        pmst = p1 + (sw & 1u ? f1 : 0.0f) + (algo & 2u && algo != 3u ? fmst : algo == 1u ? fmst : 0.0f);
        ps = p1 + sp + (sw & 2u || !sync ? f1 : 0.0f) + (algo != 2u ? fmst : 0.0f);
        in1 = (uint32_t)(fm_minf(440.0f * fm_exp2f((ps - 69.0f) * (1.0f / 12.0f)), 18000.0f) * (4294967296.0f / SR));
        in2 = (uint32_t)(fm_minf(440.0f * fm_exp2f((pmst - 69.0f) * (1.0f / 12.0f)), 18000.0f) * (4294967296.0f / SR));
        for (i = 0; i < CT; i++) { isl[i] = in1; imst[i] = in2; }
        if (fm_fabsf(fd) > 0.01f) {
            uint32_t q = pha2[0], q1 = sync ? v->pm : v->p1[0], qi = inc2[0];
            float fs = fd * (1.0f / 12.0f), lim = 0.45f * 4294967296.0f;
            for (i = 0; i < CT; i++) {
                float mo, r;
                if (s2 == 7u) mo = o2[i];
                else if (s2 == 0u) { mo = fm_sin_turns((float)q * (0.5f * TOF)); q += qi; }
                else mo = fm_sin_turns((float)(s2 == 2u ? (q1 >> 1) + v->sub : q1) * (0.5f * TOF));
                r = fm_exp2f(fs * mo);
                if (algo != 2u) isl[i] = (uint32_t)fm_minf((float)in1 * r, lim);
                if (algo == 1u || algo == 2u) imst[i] = (uint32_t)fm_minf((float)in2 * r, lim);
                if (s2 == 1u || s2 == 2u) {     /* itself: the phase it will have, an octave lower for the sub */
                    uint32_t st = algo == 2u ? imst[i] : isl[i], o = q1;
                    q1 += st;
                    if (q1 < o) v->sub ^= 0x80000000u;
                }
            }
        }
        for (i = 0; i < CT; i++) pha1[i] = v->p1[0] + (i + 1u) * in1;   /* (the multi-saw's first; with sync there is no sine) */
        if (sync) {
            osc_sync(v, w1 > 6u ? 0u : w1, imst, isl, pw1, v->b1, sync == 2u ? wr : 0, pha2);
        } else if (w1 >= 4u) {            /* multi-saw: the width is its mix, the PWM depth its detune (0..127) */
            float det = fm_clampf(u7(E_PWMD1) + m[17], 0.0f, 127.0f) * (1.0f / 127.0f);
            osc_multi(v, in1, fm_clampf(u7(E_PW1) + m[16], 0.0f, 127.0f) * (1.0f / 127.0f), 0.0008f * det + 0.045f * det * det, v->b1);
        } else {
            float A = 0.5f, B = 0.5f, C = 0.0f, d = pw1 - 0.5f;
            if (w1 == 1u) { A = 0.8f; B = -0.8f; C = 0.8f; d = pw1; }
            else if (w1 == 2u) { A = 1.1f; B = -0.4f; }
            else if (w1 == 3u) { A = 0.8f; B = -0.4f; C = 0.4f; d = pw1; }
            const float *dmp = 0;
            float dma[CT];
            if (L[E_PWMS1] == 7u && L[E_PWMD1] != 64u) {   /* by VCO2's wave */
                float k7 = s7(E_PWMD1) * MUL(17) * (0.46f / 64.0f);
                for (i = 0; i < CT; i++) dma[i] = k7 * o2[i];
                dmp = dma;
            }
            if (fm_fabsf(d - v->d1) > 0.45f) v->d1 = d;
            osc_two(&v->p1[0], &v->q1, inc1, A, B, C, v->d1, d, v->b1, 0, pha1, dmp);
            v->d1 = d;
        }
    }
    for (i = 0; i < CT; i++) o1[i] = v->b1[i];
    for (i = 0; i < 4u; i++) v->b1[i] = v->b1[CT + i];
    edge(o1, sync && u7(E_EDGE1) < 24.0f ? 24.0f : u7(E_EDGE1) + m[15], (float)(sync ? in1 : in1) * (SR / 4294967296.0f), &v->e1a, &v->e1b, pha1, v->z1);
    /* the mixer */
    lev1 = sm_l1 * MUL(25);
    lev2 = sm_l2 * MUL(26);
    lring = sm_ring * MUL(27);
    lnoise = sm_noise * MUL(28);
    for (i = 0; i < CT; i++) {
        float y = lev1 * o1[i] + lev2 * o2[i];
        if (lring > 0.0005f) y += lring * o1[i] * o2[i];
        if (lnoise > 0.0005f) y += lnoise * 0.8f * (float)(int32_t)rnd(&v->nseed) * TOF;
        mixb[i] = 1.44f * v->x1 - 0.22f * (y + v->x2);   /* the B-spline's soft top put back */
        v->x2 = v->x1;
        v->x1 = y;
    }
    x = sm_hpf + m[33];
    if (x > 0.5f) {
        hpc = 1.0f - fm_expf(-6.2831853f * fm_minf(cutoff_hz(x), 14000.0f) / SR);
        for (i = 0; i < CT; i++) { v->hp += hpc * (mixb[i] - v->hp); mixb[i] -= v->hp; }
    } else v->hp = 0.0f;
    /* the filter's cutoff, in its own steps (12.7 an octave) */
    {
        float vs = s7(E_FVEL) * (1.0f / 64.0f), fd = sm_fegd * MUL(36);
        fd *= vs >= 0.0f ? 1.0f - vs * (1.0f - v->vel) : 1.0f + vs * v->vel;
        fc = sm_cut + m[34] + fd * feg + s7(E_KTRK) * (1.0f / 32.0f) * ((v->pitch - 60.0f) * (12.7f / 12.0f)) +
             (s7(E_FMD) + m[37]) * lvf;
        fc = fm_minf(cutoff_hz(fm_clampf(fc, -10.0f, 140.0f)), 19000.0f);
    }
    g = fm_tanf(3.14159265f * fc / SR);
    x = fm_clampf(sm_res * MUL(35), -12.0f, 102.0f);
    k = fm_exp2f(-x * (6.6f / 102.0f));   /* damping: 1 at 0, 1.7 at -12, and past 96 less than none: it sings by itself */
    if (x > 92.0f) k -= (x - 92.0f) * 0.006f;
    /* the amplifier */
    {
        float vs = s7(E_AVEL) * (1.0f / 64.0f), am = (s7(E_AMD) + m[44]) * (1.0f / 64.0f);
        amp = aeg * sm_vol * MUL(43);
        amp *= vs >= 0.0f ? 1.0f - vs * (1.0f - v->vel * v->vel) : 1.0f + vs * v->vel;
        amp *= am >= 0.0f ? 1.0f - am * 0.5f * (1.0f - lva) : 1.0f + am * 0.5f * (1.0f + lva);
        amp = fm_maxf(amp, 0.0f);
    }
    if (P.uni) amp *= 0.6f;
    fbk = sm_fb * MUL(42) * 2.2f;
    a0 = v->amp;
    da = (amp - a0) * (1.0f / CT);
    if (v->g <= 0.0f) { v->g = g; if (u7(E_RESO) > 117.0f) v->s[0] = 1.0f; }   /* something for it to sing from */
    gi = (g - v->g) * (1.0f / CT);
    g = v->g;
#define SATC (0.045f / (1.0f + 1.4f * g))   /* the recordings are clean: only what sings by itself is held */
#define SVF(ic1, ic2, in_, kk) \
        float a1 = 1.0f / (1.0f + g * (g + (kk))), v3 = (in_) - ic2, v1 = a1 * (ic1 + g * v3), v2; \
        v1 = fm_clampf(v1, -3.6f, 3.6f); v1 -= g * SATC * v1 * v1 * v1; v2 = ic2 + g * v1; \
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
#define LOOP(...) for (i = 0; i < CT; i++) { float in_s = mixb[i], y; g += gi; a0 += da; \
        if (fbk > 0.0f) in_s += fbk * fm_clampf(v->last, -1.0f, 1.0f); __VA_ARGS__; y *= a0; v->last = y; out[i] += y; }
    {
        float s0 = v->s[0], s1 = v->s[1], s2 = v->s[2], s3 = v->s[3], s5 = v->s5, k1, k2, mk;
        switch (L[E_FTYPE]) {
        default:                          /* 24 dB: a Butterworth pair at 0, the resonance in the sharp half */
            k1 = 0.765f * k; k2 = 1.848f - 0.9f * fm_clampf(x * (1.0f / 102.0f), 0.0f, 1.0f); mk = 1.0f / (1.0f + fm_maxf(x, 0.0f) * 0.004f);
            LOOP({ float t; { SVF(s2, s3, in_s * mk, k2) t = v2; } { SVF(s0, s1, t, k1) y = v2; } })
            break;
        case 1:                           /* 18 dB */
            k1 = k; mk = 1.0f / (1.0f + fm_maxf(x, 0.0f) * 0.004f);
            LOOP({ float t, q = g / (1.0f + g); t = q * (in_s * mk - s5); y = t + s5; s5 = y + t; { SVF(s0, s1, y, k1) y = v2; } })
            break;
        case 2:                           /* 12 dB */
            k1 = 1.414f * k; mk = 1.0f / (1.0f + fm_maxf(x, 0.0f) * 0.004f);
            LOOP({ SVF(s0, s1, in_s * mk, k1) y = v2; })
            break;
        case 3:                           /* band pass */
            k1 = 1.414f * k; mk = 0.35f + 0.65f * k1;
            LOOP({ SVF(s0, s1, in_s * mk, k1) y = 1.4f * v1; })
            break;
        case 4:                           /* high pass */
            k1 = 1.414f * k; mk = 1.0f / (1.0f + fm_maxf(x, 0.0f) * 0.004f);
            LOOP({ SVF(s0, s1, in_s * mk, k1) y = in_s * mk - k1 * v1 - v2; })
            break;
        case 5:                           /* band eliminate: the resonance sets how narrow */
            k1 = 1.414f * k;
            LOOP({ SVF(s0, s1, in_s, k1) y = in_s - k1 * v1; })
            break;
        }
        v->s[0] = fm_flush(s0); v->s[1] = fm_flush(s1); v->s[2] = fm_flush(s2); v->s[3] = fm_flush(s3); v->s5 = fm_flush(s5);
    }
    v->g = g;
    v->amp = amp;
    v->age += DT;
}

/* ------------------------------------------------------------ rhythm sounds --- */
#define ND 8
typedef struct {
    const uint8_t *p;                    /* 4-bit ADPCM, or 16-bit samples: idx 255, or six bits on a logarithmic scale: 254 */
    uint32_t n, at, age, loop;           /* loop: where a held sound goes on from; 0 it plays out */
    float fr, step, sm, s0, s1, s2, a, l, r, env, rel;   /* four points round where it is */
    int32_t pred, idx, lp, li;           /* the decoder's state at the loop's start */
    uint8_t trk, off, fall, in;
} drum_t;
static drum_t D[ND];
static uint32_t dage;
static const int16_t IMA_STEP[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
    1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132,
    7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
static const int8_t IMA_IDX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
static const float LG6[32] = {0.000000f, 0.001605f, 0.003468f, 0.005630f, 0.008139f, 0.011051f, 0.014431f, 0.018352f, 0.022904f, 0.028186f, 0.034315f, 0.041429f, 0.049685f, 0.059266f, 0.070385f, 0.083290f, 0.098265f, 0.115645f, 0.135814f, 0.159221f, 0.186386f, 0.217911f, 0.254498f, 0.296957f, 0.346232f, 0.403417f, 0.469782f, 0.546800f, 0.636182f, 0.739912f, 0.860294f, 1.000000f};     /* (101^(k/31) - 1) / 100 */
static const float LG8[128] = {            /* the same in eight */
    0.000000f, 0.000175f, 0.000358f, 0.000549f, 0.000748f, 0.000957f, 0.001174f, 0.001402f, 0.001640f, 0.001888f, 0.002147f, 0.002418f,
    0.002701f, 0.002996f, 0.003305f, 0.003628f, 0.003964f, 0.004316f, 0.004684f, 0.005068f, 0.005469f, 0.005889f, 0.006326f, 0.006784f,
    0.007261f, 0.007761f, 0.008282f, 0.008827f, 0.009396f, 0.009990f, 0.010611f, 0.011259f, 0.011937f, 0.012645f, 0.013384f, 0.014156f,
    0.014963f, 0.015806f, 0.016686f, 0.017606f, 0.018567f, 0.019571f, 0.020619f, 0.021714f, 0.022858f, 0.024054f, 0.025302f, 0.026606f,
    0.027969f, 0.029392f, 0.030879f, 0.032432f, 0.034055f, 0.035749f, 0.037520f, 0.039370f, 0.041302f, 0.043320f, 0.045428f, 0.047631f,
    0.049932f, 0.052335f, 0.054846f, 0.057469f, 0.060208f, 0.063071f, 0.066060f, 0.069184f, 0.072446f, 0.075855f, 0.079415f, 0.083134f,
    0.087020f, 0.091078f, 0.095318f, 0.099747f, 0.104374f, 0.109207f, 0.114256f, 0.119531f, 0.125040f, 0.130796f, 0.136808f, 0.143089f,
    0.149650f, 0.156504f, 0.163664f, 0.171143f, 0.178956f, 0.187118f, 0.195644f, 0.204551f, 0.213855f, 0.223575f, 0.233728f, 0.244334f,
    0.255414f, 0.266988f, 0.279079f, 0.291709f, 0.304903f, 0.318686f, 0.333084f, 0.348124f, 0.363836f, 0.380249f, 0.397395f, 0.415306f,
    0.434016f, 0.453561f, 0.473978f, 0.495307f, 0.517588f, 0.540863f, 0.565176f, 0.590575f, 0.617108f, 0.644824f, 0.673778f, 0.704024f,
    0.735619f, 0.768625f, 0.803104f, 0.839121f, 0.876746f, 0.916051f, 0.957109f, 1.000000f};
static inline float ima(drum_t *d)
{
    uint32_t c;
    int32_t st, df;
    if (d->idx == 255) { const uint8_t *q = d->p + 2u * d->at++; return (float)(int16_t)(q[0] | q[1] << 8) * (1.0f / 32768.0f); }
    if (d->idx == 253) { c = d->p[d->at++]; return c & 128u ? -LG8[c & 127u] : LG8[c]; }
    if (d->idx == 254) {
        const uint8_t *q = d->p + (d->at >> 2) * 3u;
        uint32_t b = (d->at++ & 3u) * 6u;
        c = ((uint32_t)q[b >> 3] | (uint32_t)(b < 18u ? q[(b >> 3) + 1u] : 0u) << 8) >> (b & 7u) & 63u;
        return c & 32u ? -LG6[c & 31u] : LG6[c];
    }
    c = d->p[d->at >> 1];
    st = IMA_STEP[d->idx]; df = st >> 3;
    c = d->at & 1u ? c >> 4 : c & 15u;
    d->at++;
    if (c & 4u) df += st;
    if (c & 2u) df += st >> 1;
    if (c & 1u) df += st >> 2;
    d->pred += c & 8u ? -df : df;
    if (d->pred > 32767) d->pred = 32767;
    if (d->pred < -32768) d->pred = -32768;
    d->idx += IMA_IDX[c & 7u];
    if (d->idx < 0) d->idx = 0;
    if (d->idx > 88) d->idx = 88;
    return (float)d->pred * (1.0f / 32768.0f);
}
static float drum_next(drum_t *d)
{
    if (d->loop) {
        if (d->at == d->loop && !d->in) {
            d->in = 1; d->lp = d->pred; d->li = d->idx;
            if (d->fall && !d->off) d->rel = 1.0f - 10.0f / ((float)d->fall * SR);
        } else if (d->at >= d->n) { d->at = d->loop; d->pred = d->lp; d->idx = d->li; }
    }
    return ima(d);
}
/* where each stands before the track's own PAN: bass drums and snares in the middle, the metal and the hands around them, as a kit is set up */
static const int8_t KIT_PAN[121] = {[59] = -8, [65] = 14, [66] = -18, [67] = 26, [68] = 26, [69] = 30, [70] = 30, [71] = 24, [72] = 24, [73] = 28, [74] = 28,
    [75] = -30, [76] = -12, [77] = 14, [78] = 32, [79] = -34, [80] = -30, [81] = 38, [82] = -36, [83] = -42, [84] = -28, [85] = 22, [86] = 40, [87] = -24, [88] = 24,
    [89] = -34, [90] = 38, [91] = -44, [92] = 44, [93] = -14};
static void drum_on(uint32_t trk, uint32_t inst, float vel, int32_t pitch)
{
    drum_t *d = D;
    uint32_t i;
    const drum_smp_t *s;
    float pan;
    if (inst > 120u) return;
    s = &DRUM[inst];
    for (i = 0; i < ND; i++) {
        if (!D[i].p) { d = &D[i]; break; }
        if (D[i].age < d->age) d = &D[i];
    }
    d->p = DRUM_DATA + s->off;
    d->n = s->n; d->at = 0; d->age = ++dage; d->loop = s->loop; d->fall = s->fall; d->in = 0;
    d->pred = 0; d->idx = *d->p++; d->fr = 0.0f; d->sm = d->s0 = 0.0f; d->s1 = ima(d); d->s2 = ima(d);
    d->step = (float)s->rate / SR * fm_exp2f(((float)pitch + (float)s->tune * 0.01f) / 12.0f);
    d->a = vel * fm_sqrtf(vel) * (float)s->gain * (1.0f / 128.0f);   /* (measured: the power of 1.5) */
    d->env = 1.0f; d->off = 0; d->rel = 1.0f;
    d->trk = (uint8_t)trk;
    pan = P.part[trk][M_PAN] ? ((float)P.part[trk][M_PAN] - 64.0f) * (1.0f / 63.0f) : (float)(int32_t)rnd(&seed) * TOF * 0.8f;
    pan = fm_clampf(pan + (float)KIT_PAN[inst] * 0.01f, -1.0f, 1.0f);
    d->l = fm_minf(1.0f - pan, 1.0f);
    d->r = fm_minf(1.0f + pan, 1.0f);
}
static void drum_off(uint32_t trk)       /* (measured: gone by 20 dB some 40 ms after the gate) */
{
    uint32_t i;
    for (i = 0; i < ND; i++)
        if (D[i].p && D[i].trk == trk && !D[i].off) { D[i].off = 1; D[i].rel = 1.0f - 1.0f / (0.016f * SR); }
}
static void drum_cut(uint32_t trk)       /* a held sound (the basses, the waves) ends where the track's next one begins; a drum rings out */
{
    uint32_t i;
    for (i = 0; i < ND; i++)
        if (D[i].p && D[i].trk == trk && D[i].loop && !D[i].off) { D[i].off = 1; D[i].rel = 1.0f - 1.0f / (0.004f * SR); }
}
static float dbus[3][2][CT], dflt[3][2][2];   /* each rhythm track, stereo, and its filter's states */
static void drums_tick(void)
{
    uint32_t i, k, c;
    for (k = 0; k < 3u; k++)
        for (i = 0; i < CT; i++) dbus[k][0][i] = dbus[k][1][i] = 0.0f;
    for (k = 0; k < ND; k++) {
        drum_t *d = &D[k];
        float *l, *r, fr, env;
        if (!d->p) continue;
        l = dbus[d->trk - 1u][0];
        r = dbus[d->trk - 1u][1];
        fr = d->fr; env = d->env;
        for (i = 0; i < CT; i++) {
            float y;
            while (fr >= 1.0f) {
                fr -= 1.0f;
                d->sm = d->s0; d->s0 = d->s1; d->s1 = d->s2;
                if (d->at < d->n || d->loop) d->s2 = drum_next(d);
                else if (d->s1 == 0.0f) { d->p = 0; break; }
                else d->s2 = 0.0f;
            }
            if (!d->p) break;
            {                            /* a cubic through them: the hats keep their top */
                float c1 = 0.5f * (d->s1 - d->sm), c2 = d->sm - 2.5f * d->s0 + 2.0f * d->s1 - 0.5f * d->s2, c3 = 0.5f * (d->s2 - d->sm) + 1.5f * (d->s0 - d->s1);
                y = (((c3 * fr + c2) * fr + c1) * fr + d->s0) * d->a * env;
            }
            env *= d->rel;
            fr += d->step;
            l[i] += y * d->l;
            r[i] += y * d->r;
        }
        d->fr = fr;
        d->env = env;
        if (env < 0.0005f) d->p = 0;
    }
    /* each track's low-pass, open and flat at 0 / 0 */
    for (k = 0; k < 3u; k++) {
        int32_t cu = (int32_t)P.part[k + 1u][M_CUT] - 64, re = (int32_t)P.part[k + 1u][M_RES] - 64;
        float g, kk;
        if (cu >= 0 && re <= 0) continue;
        g = fm_tanf(3.14159265f * fm_minf(17000.0f * fm_exp2f((float)cu * (8.0f / 64.0f)), 18000.0f) / SR);
        kk = 1.414f * fm_exp2f((float)-re * (5.0f / 64.0f));
        for (c = 0; c < 2u; c++) {
            float s0 = dflt[k][c][0], s1 = dflt[k][c][1], *b = dbus[k][c];
            for (i = 0; i < CT; i++) { SVF(s0, s1, b[i], kk) b[i] = v2; }
            dflt[k][c][0] = fm_flush(s0);
            dflt[k][c][1] = fm_flush(s1);
        }
    }
}

/* ------------------------------------------------ the synth's distortion and EQ --- */
static struct { float lp1, lp2, dc, dcx, pre, u1[HB_UP], u2[HB_UP], d1[HB_DN], d2[HB_DN]; } ds;
static inline float shape(float x, uint32_t amp)
{
    switch (amp) {
    case 0: return fm_clampf(x, -1.0f, 1.0f);                        /* no amp: clipped hard */
    case 1: x = fm_clampf(x, -3.0f, 3.0f); return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);   /* stack: tight, symmetrical */
    case 2: x += 0.25f; return x / (1.0f + fm_fabsf(x)) * 1.35f - 0.27f;   /* combo: softer, one side sooner */
    default: x = x > 0.0f ? 1.0f - fm_expf(-x) : -0.7f + 0.7f * fm_expf(x * 1.4f); return x * 1.15f;   /* tube */
    }
}
static void dist_tick(float *b)
{
    uint32_t i;
    float w, dr, c, dg, lv;
    if (!L[E_DSW]) return;
    w = fm_clampf(((float)L[E_DWET] - 1.0f) * (1.0f / 126.0f), 0.0f, 1.0f);
    if (w < 0.004f) return;
    dr = (float)P.drive * 0.01f;
    dr = 1.0f + 45.0f * dr * dr;
    lv = (float)P.dlevel * 0.0105f / (1.0f + 0.25f * fm_log2f(dr) * 0.5f);
    c = P.dlpf >= 60u ? 1.0f : 1.0f - fm_expf(-6.2831853f * fm_minf(table2_hz(P.dlpf), 16000.0f) / (4.0f * SR));
    dg = fm_minf(2.0f * w, 1.0f) * lv;
    w = fm_minf(2.0f - 2.0f * w, 1.0f);     /* D63 dry, D=W both, W63 distorted only */
    {                                       /* all of it at four times the rate, the dry sound too: so both stay together */
        float a[2u * CT], u[4u * CT], t[HB_DN + 4u * CT];
        hb_up(ds.u1, b, CT, a, t); hb_up(ds.u2, a, 2u * CT, u, t);
        for (i = 0; i < 4u * CT; i++) {
            float x = u[i], y;
            ds.pre += 0.003f * (x - ds.pre);    /* the lowest bass kept out of the drive */
            y = shape((x - 0.6f * ds.pre) * dr, P.amp);
            ds.lp1 += c * (y - ds.lp1);
            ds.lp2 += c * (ds.lp1 - ds.lp2);
            ds.dc = ds.lp2 - ds.dcx + 0.999625f * ds.dc;
            ds.dcx = ds.lp2;
            u[i] = w * x + dg * ds.dc;
        }
        hb_down(ds.d2, u, 2u * CT, a, t); hb_down(ds.d1, a, CT, b, t);
    }
}
typedef struct { float b0, b1, b2, a1, a2, z1, z2; } bq_t;
static bq_t EQ[3];
static uint32_t eq_key[3];
static void eq_set(uint32_t k, float hz, float db, float q)
{
    bq_t *e = &EQ[k];
    float A = fm_exp2f(db * (1.0f / 12.0412f)), w = 6.2831853f * fm_minf(hz, 19000.0f) / SR, s = fm_sinf(w), c = fm_cosf(w), al, n, r;
    if (k == 1u) {
        al = s / (2.0f * q);
        n = 1.0f / (1.0f + al / A);
        e->b0 = (1.0f + al * A) * n; e->b1 = -2.0f * c * n; e->b2 = (1.0f - al * A) * n;
        e->a1 = e->b1; e->a2 = (1.0f - al / A) * n;
        return;
    }
    al = s * 0.7071f;
    r = 2.0f * fm_sqrtf(A) * al;
    if (k == 0u) {
        n = 1.0f / ((A + 1.0f) + (A - 1.0f) * c + r);
        e->b0 = A * ((A + 1.0f) - (A - 1.0f) * c + r) * n; e->b1 = 2.0f * A * ((A - 1.0f) - (A + 1.0f) * c) * n;
        e->b2 = A * ((A + 1.0f) - (A - 1.0f) * c - r) * n; e->a1 = -2.0f * ((A - 1.0f) + (A + 1.0f) * c) * n;
        e->a2 = ((A + 1.0f) + (A - 1.0f) * c - r) * n;
    } else {
        n = 1.0f / ((A + 1.0f) - (A - 1.0f) * c + r);
        e->b0 = A * ((A + 1.0f) + (A - 1.0f) * c + r) * n; e->b1 = -2.0f * A * ((A - 1.0f) + (A + 1.0f) * c) * n;
        e->b2 = A * ((A + 1.0f) + (A - 1.0f) * c - r) * n; e->a1 = 2.0f * ((A - 1.0f) - (A + 1.0f) * c) * n;
        e->a2 = ((A + 1.0f) - (A - 1.0f) * c - r) * n;
    }
}
static void eq_tick(float *b)
{
    static const uint8_t AT[3][2] = {{0, 1}, {2, 3}, {5, 6}};
    uint32_t k, i;
    for (k = 0; k < 3u; k++) {
        uint32_t f = P.eq[AT[k][0]], gn = P.eq[AT[k][1]], key = f | gn << 8 | (uint32_t)(k == 1u ? P.eq[4] : 0) << 16;
        bq_t *e = &EQ[k];
        if (gn == 64u) continue;
        if (key != eq_key[k]) { eq_set(k, table2_hz((int32_t)f), (float)gn - 64.0f, (float)P.eq[4] * 0.1f); eq_key[k] = key; }
        for (i = 0; i < CT; i++) {
            float x = b[i], y = e->b0 * x + e->z1;
            e->z1 = e->b1 * x - e->a1 * y + e->z2;
            e->z2 = e->b2 * x - e->a2 * y;
            b[i] = y;
        }
    }
}

/* ----------------------------------------------------------------- effects --- */
/* one effect at a time, over all four tracks, each with its own amount; they share one memory */
#define FXN 65536u
static union { int16_t s[FXN]; float f[FXN / 2u]; } FXM PLAT_POOL;
static struct {
    uint32_t w, half, key;
    float lp[2], hp[2], hx[2], up[2], d, ph, fb[2], ap[2][8], damp[8], px[2];
    float acc[2];
    uint16_t at[8];
} fx;
static inline int16_t f2s(float x) { return (int16_t)(int32_t)(fm_clampf(x, -1.0f, 1.0f) * 32767.0f); }

#include "room.h"
#include "warm.h"
#define WARM 2.3f
static void fx_delay(const float *il, const float *ir, float *ol, float *or_, uint32_t var)
{
    /* kept at half the rate: 1.5 s in stereo, 3 s in mono; longer than that, half the time */
    static const uint8_t DIV[16] = {6, 8, 12, 16, 18, 24, 32, 36, 48, 64, 72, 72, 96, 96, 96, 96};   /* of a whole note, /192 */
    float max = var ? 32000.0f : 65000.0f, dt = 240.0f / 192.0f * (float)DIV[LP.fxp > 127.0f ? 15 : (uint32_t)LP.fxp >> 3] *
                (SR * 0.5f) / ((float)EV.bpm10 * 0.1f);
    uint32_t i;
    while (dt > max) dt *= 0.5f;
    if (fx.d < 8.0f || fm_fabsf(fx.d - dt) > 0.3f * dt) fx.d = dt;
    for (i = 0; i < CT; i += 2u) {
        float a, b, xl = 0.5f * (il[i] + il[i + 1]), xr = 0.5f * (ir[i] + ir[i + 1]);
        uint32_t ip, m = var ? 32767u : 65535u, base = var ? 32768u : 0u, r0, r1;
        float fr;
        fx.d += 0.0006f * (dt - fx.d);
        ip = (uint32_t)fx.d;
        fr = fx.d - (float)ip;
        fx.w = (fx.w + 1u) & m;
        r0 = (fx.w - ip) & m; r1 = (r0 - 1u) & m;
        a = ((float)FXM.s[r0] + ((float)FXM.s[r1] - (float)FXM.s[r0]) * fr) * (1.0f / 32768.0f);
        b = var ? ((float)FXM.s[base + r0] + ((float)FXM.s[base + r1] - (float)FXM.s[base + r0]) * fr) * (1.0f / 32768.0f) : a;
        fx.lp[0] += 0.62f * (a - fx.lp[0]);
        fx.lp[1] += 0.62f * (b - fx.lp[1]);
        if (var == 0u) FXM.s[fx.w] = f2s(0.35f * (xl + xr) + 0.55f * fx.lp[0]);
        else if (var == 1u) { FXM.s[fx.w] = f2s(0.7f * xl + 0.55f * fx.lp[0]); FXM.s[base + fx.w] = f2s(0.7f * xr + 0.55f * fx.lp[1]); }
        else { FXM.s[fx.w] = f2s(0.45f * (xl + xr) + 0.6f * fx.lp[1]); FXM.s[base + fx.w] = f2s(0.6f * fx.lp[0]); }
        ol[i] += 0.7f * (fx.up[0] + a); ol[i + 1] += 1.4f * a;
        or_[i] += 0.7f * (fx.up[1] + b); or_[i + 1] += 1.4f * b;
        fx.up[0] = a; fx.up[1] = b;
    }
}

static const uint16_t RVN[8] = {1433, 1601, 1867, 2053, 2251, 2399, 2617, 2797};   /* the network's eight lines */
static void fx_reverb(const float *il, const float *ir, float *ol, float *or_)
{
    uint32_t i, k;
    float t = LP.fxp < 96.0f ? 0.3f + LP.fxp * 0.049f : 5.0f + (LP.fxp - 96.0f) * 0.355f;   /* table #2: 0.3 .. 16 s */
    float dm = 0.75f - 0.0045f * LP.fxp, gn[8], *f = FXM.f;
    for (k = 0; k < 8u; k++) gn[k] = fm_exp2f(-9.966f * (float)RVN[k] / (t * SR));
    for (i = 0; i < CT; i++) {
        float s = 0.0f, d[8], in[2] = {il[i], ir[i]};
        uint32_t base = 0;
        for (k = 0; k < 8u; k++) {
            d[k] = f[base + fx.at[k]];
            fx.damp[k] += dm * (d[k] - fx.damp[k]);
            d[k] = fx.damp[k] * gn[k];
            s += d[k];
            base += RVN[k];
        }
        s *= 0.25f;
        base = 0;
        for (k = 0; k < 8u; k++) {
            f[base + fx.at[k]] = fm_flush(d[k] - s + 0.35f * in[k & 1u]);
            if (++fx.at[k] >= RVN[k]) fx.at[k] = 0;
            base += RVN[k];
        }
        ol[i] += 0.85f * (d[0] - d[2] + d[4] - d[6]);
        or_[i] += 0.85f * (d[1] - d[3] + d[5] - d[7]);
    }
}

static void fx_mod(const float *il, const float *ir, float *ol, float *or_, uint32_t var)   /* flanger 1, 2, chorus */
{
    float in = fx_hz(LP.fxp) / SR, ce = var == 2u ? 0.0085f : var ? 0.0042f : 0.0024f, dp = var == 2u ? 0.0022f : var ? 0.0036f : 0.0019f;
    float fb = var == 2u ? 0.0f : var ? -0.72f : 0.78f;
    uint32_t i;
    dp /= 1.0f + 0.12f * in * SR;           /* less depth as it gets fast */
    for (i = 0; i < CT; i++) {
        uint32_t c;
        const float x[2] = {il[i], ir[i]};
        float o[2];
        fx.ph += in;
        if (fx.ph >= 1.0f) fx.ph -= 1.0f;
        fx.w = (fx.w + 1u) & 2047u;
        for (c = 0; c < 2u; c++) {
            float ph = fx.ph + (c ? 0.25f : 0.0f), d, fr, *f = FXM.f + 2048u * c;
            uint32_t ip;
            d = (ce + dp * fm_sin_turns(ph >= 1.0f ? ph - 1.0f : ph)) * SR;
            ip = (uint32_t)d;
            fr = d - (float)ip;
            d = f[(fx.w - ip) & 2047u];
            d += (f[(fx.w - ip - 1u) & 2047u] - d) * fr;
            f[fx.w] = fm_flush(x[c] + fb * d);
            o[c] = d;
        }
        ol[i] += o[0];
        or_[i] += o[1];
    }
}

static void fx_phaser(const float *il, const float *ir, float *ol, float *or_, uint32_t var)
{
    uint32_t st = var == 0u ? 4u : var == 1u ? 6u : 8u, i, c, k;
    float in = fx_hz(LP.fxp) * DT, fb = var == 0u ? 0.35f : var == 1u ? 0.6f : 0.75f, co[2];
    fx.ph += in;
    if (fx.ph >= 1.0f) fx.ph -= 1.0f;
    for (c = 0; c < 2u; c++) {
        float ph = fx.ph + (c ? 0.18f : 0.0f), g = fm_tanf(3.14159265f * 650.0f * fm_exp2f(1.9f * fm_sin_turns(ph >= 1.0f ? ph - 1.0f : ph)) / SR);
        co[c] = (g - 1.0f) / (g + 1.0f);
    }
    for (i = 0; i < CT; i++)
        for (c = 0; c < 2u; c++) {
            float x = (c ? ir[i] : il[i]) + fb * fx.fb[c], dry = c ? ir[i] : il[i];
            for (k = 0; k < st; k++) {
                float y = co[c] * x + fx.ap[c][k];
                fx.ap[c][k] = fm_flush(x - co[c] * y);
                x = y;
            }
            fx.fb[c] = fm_clampf(x, -2.0f, 2.0f);
            if (c) or_[i] += 0.7f * (dry + x); else ol[i] += 0.7f * (dry + x);
        }
}

static void fx_amp(const float *il, const float *ir, float *ol, float *or_, uint32_t var)
{
    float dr = 1.5f + LP.fxp * LP.fxp * (40.0f / 16129.0f), lv = 0.8f / (1.0f + 0.12f * fm_log2f(dr)), c = var == 0u ? 0.42f : var == 1u ? 0.3f : 0.55f;
    uint32_t i, k;
    for (i = 0; i < CT; i++)
        for (k = 0; k < 2u; k++) {
            float x = (k ? ir[i] : il[i]) * dr, y;
            y = 0.5f * (shape(0.5f * (x + fx.px[k]), var + 1u) + shape(x, var + 1u));
            fx.px[k] = x;
            fx.lp[k] += c * (y - fx.lp[k]);
            fx.acc[k] += c * (fx.lp[k] - fx.acc[k]);
            y = fx.acc[k] - fx.hx[k] + 0.996f * fx.hp[k];
            fx.hx[k] = fx.acc[k];
            fx.hp[k] = y;
            if (k) or_[i] += lv * y; else ol[i] += lv * y;
        }
}

/* ------------------------------------------------------------------- notes --- */
static uint8_t held[16], nheld;          /* the synth's keys down, oldest first */
static uint8_t heldv[16];
static void voice_start(voice_t *v, uint32_t note, float vel, int retrig, uint32_t uni)
{
    int was = v->on;
    v->target = (float)note;
    v->note = (uint8_t)note;
    v->held = 1;
    v->uni = (uint8_t)uni;
    if (!was) {
        uint32_t i;
        float at = v->pitch;
        uint32_t sd = rnd(&seed);
        for (i = 0; i < 7u; i++) v->p1[i] = rnd(&seed);
        for (i = 0; i < CT + 4u; i++) v->b1[i] = v->b2[i] = 0.0f;
        for (i = 0; i < 4u; i++) v->s[i] = 0.0f;
        v->p2 = v->pm = 0; v->q1 = v->q2 = 0; v->p1[0] = 0;
        if (P.uni) { v->p1[0] = sd; v->p2 = sd ^ 0x5A5A5A5Au; }
        v->q1 = v->p1[0]; v->q2 = v->p2;
        v->z1[0] = v->z1[1] = v->p1[0]; v->z2[0] = v->z2[1] = v->p2;
        v->e1a = v->e1b = v->e2a = v->e2b = v->x1 = v->x2 = v->hp = v->s5 = v->last = 0.0f;
        v->g = 0.0f; v->amp = 0.0f; v->nseed = sd; v->nval = 0.0f;
        v->d1 = v->d2 = 0.0f;
        v->feg.l = v->aeg.l = 0.0f;
        if (at < 1.0f) v->pitch = (float)note;
    }
    if (!was || retrig) {
        v->vel = vel;
        v->rndk = (float)(rnd(&seed) >> 8) * (1.0f / 16777216.0f);
        v->peg.st = 1; v->peg.l = 0.0f;
        v->feg.st = 1; v->aeg.st = 1;
        if (atk_s((float)L[E_FA]) > 0.0f && !was) v->feg.l = 0.0f;
        v->l1t = 0.0f;
        if (L[E_LFO_RESET]) { v->l1.ph = v->l2.ph = 0; }
        v->age = 0.0f;
    }
    v->on = 1;
}
static float last_pitch;
static void synth_on(uint32_t note, uint32_t vel)
{
    uint32_t i, mode = P.uni ? 2u : L[E_KEYMODE];
    float fv = (float)vel * (1.0f / 127.0f);
    int leg = nheld > 0;
    for (i = 0; i < nheld; i++)
        if (held[i] == note) { for (; i + 1u < nheld; i++) { held[i] = held[i + 1u]; heldv[i] = heldv[i + 1u]; } nheld--; break; }
    if (nheld == 16u) { for (i = 0; i < 15u; i++) { held[i] = held[i + 1u]; heldv[i] = heldv[i + 1u]; } nheld--; }
    held[nheld] = (uint8_t)note;
    heldv[nheld++] = (uint8_t)vel;
    if (mode) {                          /* mono, legato, unison: the voices 0 (.. 3) */
        uint32_t n = P.uni ? 4u : 1u;
        for (i = 0; i < NV; i++)
            if (i >= n && V[i].on && V[i].aeg.st != 3) { V[i].aeg.st = 3; V[i].feg.st = 3; V[i].held = 0; }
        for (i = 0; i < n; i++) {
            if (!V[i].on || (L[E_PORTA_MODE] && !leg)) V[i].pitch = L[E_PORTA_MODE] || last_pitch < 1.0f ? (float)note : last_pitch;
            voice_start(&V[i], note, fv, mode == 1u || !leg || V[i].aeg.st == 3, i);
        }
    } else {
        voice_t *v = 0;
        for (i = 0; i < NV; i++) if (V[i].on && V[i].note == note && !V[i].held) { v = &V[i]; break; }
        if (!v) for (i = 0; i < NV; i++) if (!V[i].on) { v = &V[i]; break; }
        if (!v) for (i = 0; i < NV; i++) if (!V[i].held && (!v || V[i].aeg.l < v->aeg.l)) v = &V[i];
        if (!v) { v = &V[0]; for (i = 1; i < NV; i++) if (V[i].age > v->age) v = &V[i]; }
        v->pitch = last_pitch > 0.5f && L[E_PORTA] ? last_pitch : (float)note;
        voice_start(v, note, fv, 1, 0);
    }
    last_pitch = (float)note;
}
static void synth_off(uint32_t note)
{
    uint32_t i, j, was = 255u, mode = P.uni ? 2u : L[E_KEYMODE];
    for (i = 0; i < nheld; i++)
        if (held[i] == note) { was = i; for (j = i; j + 1u < nheld; j++) { held[j] = held[j + 1u]; heldv[j] = heldv[j + 1u]; } nheld--; break; }
    if (mode) {
        if (was == 255u) return;
        if (nheld) {                     /* back to the key still down */
            uint32_t n = P.uni ? 4u : 1u, k = held[nheld - 1u];
            if (was == nheld)
                for (i = 0; i < n; i++) voice_start(&V[i], k, (float)heldv[nheld - 1u] * (1.0f / 127.0f), mode == 1u, i);
            last_pitch = (float)k;
            return;
        }
        for (i = 0; i < NV; i++) if (V[i].on) { V[i].held = 0; if (!hold1) V[i].aeg.st = V[i].feg.st = 3; }
        return;
    }
    for (i = 0; i < NV; i++)
        if (V[i].on && V[i].held && V[i].note == note) { V[i].held = 0; if (!hold1) V[i].aeg.st = V[i].feg.st = 3; }
}
static void all_off(void)
{
    uint32_t i;
    nheld = 0;
    for (i = 0; i < NV; i++) { V[i].held = 0; if (V[i].on) V[i].aeg.st = V[i].feg.st = 3; }
    for (i = 1; i < 4u; i++) drum_off(i);
}

/* the queue from the main loop and MIDI */
static volatile uint32_t evq[64];
static volatile uint32_t evw, evr;
static void ev_put(uint32_t e) { uint32_t w = evw; if (w - evr < 64u) { evq[w & 63u] = e; evw = w + 1u; } }
void eng_note(uint32_t t, uint32_t n, uint32_t v) { ev_put(t << 16 | (n & 127u) << 8 | (v & 127u)); }

/* --------------------------------------------------------------- sequencer --- */
static struct {
    float pos;                           /* in steps, from the pattern's first */
    uint32_t next;                       /* the next step to play: 0 .. len (len: the bar's end) */
    float off[4][4];                     /* note-offs due, in ticks; <= 0 none */
    uint8_t offn[4][4];
    float bars;                          /* since the start, for the Free EG */
    float clk;                           /* clock ticks owed */
    int32_t roll_at; uint8_t roll_n;     /* the roll's first step */
    float roll_pos; uint32_t roll_next;
    /* an outside clock */
    uint32_t ext_seen, ext_n, ext_at, ext_c, ext_ring[24]; float ext_per, ext_t, tot;   /* tot: bars since the start, patterns changed or not */
    uint8_t start, stop, top;
    float fegpos; uint8_t fegrun;
    float lead, mul, mul_t;              /* bars of clicks still to go; half or double time, and for how long */
    uint8_t lead_b, mul_ask;
    float cl_ph, cl_a, cl_inc;           /* the click */
} sq;
static void click(int first) { sq.cl_ph = 0.0f; sq.cl_a = first ? 0.5f : 0.3f; sq.cl_inc = (first ? 1760.0f : 1320.0f) / SR; }
volatile uint32_t eng_mo[32], eng_mo_w; uint32_t eng_mo_r;
static void mo(uint32_t t, uint32_t n, uint32_t v) { if (eng_mo_w - eng_mo_r < 32u) { eng_mo[eng_mo_w & 31u] = t << 16 | (n & 127u) << 8 | (v & 127u); eng_mo_w++; } }
int32_t *eng_usb; float eng_usb_gain = 0.5f; uint8_t eng_dry, eng_voiced;
#define TPS (SR / CT)                    /* ticks a second */
void eng_play(int on) { if (on) sq.start = 1; else sq.stop = 1; }
void eng_top(void) { sq.top = 1; }
void eng_half(int dbl) { sq.mul_ask = dbl ? 2 : 1; }
void eng_clock(uint32_t st, uint32_t t24)
{
    if (st == 0xF8u) {
        uint32_t k;                      /* the tempo: over the last beat (or as much of it as there is) */
        if (t24 - sq.ext_at > 6000000u) sq.ext_c = 0;
        sq.ext_at = t24;
        sq.ext_ring[sq.ext_c % 24u] = t24;
        k = sq.ext_c < 24u ? sq.ext_c : 23u;
        if (k >= 3u) {
            float per = (float)(t24 - sq.ext_ring[(sq.ext_c - k) % 24u]) * (TPS / 24000000.0f) / (float)k;
            if (per > 7.0f && per < 180.0f) sq.ext_per = per;   /* 19 .. 490 bpm */
        }
        sq.ext_c++;
        sq.ext_n++;
        sq.ext_t = 0.0f;
    } else if (st == 0xFAu || st == 0xFBu) { sq.start = 1; sq.ext_n = sq.ext_seen = 0; }
    else if (st == 0xFCu) sq.stop = 1;
}
void eng_ctrl(uint32_t cc, uint32_t v)
{
    if (cc < 116u) ctl[cc] = (float)v * (1.0f / 127.0f);
    ctl_seen[cc >> 5 & 3u] |= 1u << (cc & 31u);
    if (cc == 1u) { ctl[101] = ctl[1]; ctl_seen[3] |= 1u << 5; }
    if (cc == 64u) {
        uint32_t i;
        hold1 = v >= 64u;
        if (!hold1) for (i = 0; i < NV; i++) if (V[i].on && !V[i].held) V[i].aeg.st = V[i].feg.st = 3;
    }
}
void eng_bend(int32_t v) { bend = (float)v * (1.0f / 8192.0f); ctl[97] = bend; }

static float step_time(uint32_t k, uint32_t len)   /* step k's place, swung: every second one of a pair late */
{
    float t = (float)k;
    if ((k & 1u) && len != 12u) t += ((float)P.swing - 50.0f) * 0.02f;
    return t;
}
static void play_step(uint32_t k, uint32_t len, float tps, uint32_t tracks)   /* tps: ticks a step */
{
    uint32_t t, j;
    if (P.reverse) k = len - 1u - k;
    for (t = 0; t < 4u; t++) {
        const uint8_t *q = P.seq[t];
        uint32_t vel = q[Q_VEL + k], note = q[Q_NOTE + k];
        float gt;
        if (!(tracks >> t & 1u) || (P.mute >> t & 1u) || !vel || q[Q_MUTE + k]) continue;
        gt = (float)(((uint32_t)(q[Q_GATEH + k] & 7u) << 7 | q[Q_GATEL + k]) + 1u) * (1.0f / 64.0f) * (float)P.gate * 0.01f * tps;
        if (t == 0u) {
            note = (uint32_t)((int32_t)note + eng_pitch);
            if (note > 127u) continue;
            for (j = 0; j < 4u; j++)       /* the same note still sounding: let it go first */
                if (sq.off[0][j] > 0.0f && sq.offn[0][j] == note) { synth_off(note); mo(0, note, 0); sq.off[0][j] = 0.0f; }
            synth_on(note, vel);
        } else {
            int32_t pi = q[Q_PITCH + k] & 127;
            if (pi > 63) pi -= 128;        /* seven bits, signed: -64 .. 24 */
            if (note < 36u || (note >= 108u && note < 114u)) pi += eng_pitch;   /* the rhythm tracks' basses go with the key */
            drum_cut(t);
            drum_on(t, note, (float)vel * (1.0f / 127.0f), pi);
        }
        for (j = 0; j < 3u; j++) if (sq.off[t][j] <= 0.0f) break;
        if (j == 3u && t == 0u && sq.off[0][3] > 0.0f) { synth_off(sq.offn[0][3]); mo(0, sq.offn[0][3], 0); }
        if (t) for (j = 0; j < 4u; j++) { if (sq.off[t][j] > 0.0f) mo(t, sq.offn[t][j], 0); sq.off[t][j] = 0.0f; }
        mo(t, note, vel);
        if (t) j = 0;
        sq.off[t][j] = fm_maxf(gt, 1.0f);
        sq.offn[t][j] = (uint8_t)note;
    }
}

static void feg_tick(float bars)         /* the Free EG's tracks laid over the voice */
{
    static const float LEN[10] = {2, 2, 0.5f, 1, 1.5f, 2, 3, 4, 6, 8};
    float len = P.feg_len < 10u ? LEN[P.feg_len] : ((float)P.feg_len * 0.1f + 0.0f) * (float)EV.bpm10 * (1.0f / 2400.0f), x, h;
    uint32_t t, i;
    if (len < 0.05f) len = 0.05f;
    x = bars / len;
    switch (P.feg_loop) {
    case 0: if (x > 1.0f) x = 0.99999f; break;
    case 1: x -= fm_floorf(x); break;
    case 2: if (x > 1.0f) { x = (x - 1.0f) * 2.0f; x -= fm_floorf(x); x = 0.5f + 0.5f * x; } break;
    case 3: x *= 0.5f; x -= fm_floorf(x); x = x < 0.5f ? 2.0f * x : 2.0f - 2.0f * x; break;
    default: if (x > 1.0f) { x -= 1.0f; x -= fm_floorf(x); x = x < 0.5f ? 1.0f - x : x; } break;
    }
    sq.fegpos = x;
    h = x * (float)FEG_N;
    i = (uint32_t)h;
    if (i > FEG_N - 1u) i = FEG_N - 1u;
    h -= (float)i;
    for (t = 0; t < 4u; t++) {
        uint32_t id = P.feg_prm[t], n;
        float v;
        if (!id || !P.feg_on[t]) continue;
        n = i + 1u < FEG_N ? i + 1u : P.feg_loop == 1u ? 0u : i;
        v = (float)P.feg[t][i];
        if (i + 1u < FEG_N) v += ((float)P.feg[t][n] - v) * h;   /* a jump at the loop's seam stays a jump */
        feg_param_set(0, id, (int32_t)(v + 0.5f));
    }
}

/* what a Free EG parameter number means (table <1-12>): its address, its size */
static const struct { uint8_t at, two, max; } FEGP[60] = {
    {0xFF, 0, 0}, {E_PEG_DEC, 0, 127}, {E_PEG_DEPTH, 0, 127}, {E_PEG_SW, 0, 3}, {E_PORTA, 0, 127}, {E_LFO1_WAVE, 0, 20},
    {E_LFO1_SPD, 1, 255}, {E_LFO1_DELAY, 0, 127}, {E_LFO2_SPD, 1, 255}, {E_SYNC, 0, 2}, {E_SYNC_PITCH, 0, 127},
    {E_SYNC_DEPTH, 0, 127}, {E_SYNC_SRC, 0, 4}, {E_SYNC_SW, 0, 3}, {E_FM_DEPTH, 0, 127}, {E_FM_SRC1, 0, 4}, {E_FM_SRC2, 0, 7},
    {E_WAVE1, 0, 6}, {E_COARSE1, 0, 127}, {E_FINE1, 0, 114}, {E_EDGE1, 0, 127}, {E_PW1, 0, 127}, {E_PWMD1, 0, 127},
    {E_PWMS1, 0, 7}, {E_PMD1, 1, 255}, {E_WAVE2, 0, 5}, {E_COARSE2, 0, 127}, {E_FINE2, 0, 114}, {E_EDGE2, 0, 127},
    {E_PW2, 0, 127}, {E_PWMD2, 0, 127}, {E_PWMS2, 0, 7}, {E_PMD2, 1, 255}, {E_LVL1, 0, 127}, {E_LVL2, 0, 127}, {E_RING, 0, 127},
    {E_NOISE, 0, 127}, {E_FA, 0, 127}, {E_FD, 0, 127}, {E_FS, 0, 127}, {E_FR, 0, 127}, {E_HPF, 0, 127}, {E_FTYPE, 0, 5},
    {E_CUTOFF, 0, 127}, {E_RESO, 0, 127}, {E_FEGD, 1, 255}, {E_FVEL, 0, 127}, {E_KTRK, 0, 127}, {E_FMD, 0, 127}, {E_AA, 0, 127},
    {E_AD, 0, 127}, {E_AS, 0, 127}, {E_AR, 0, 127}, {E_FEEDBACK, 0, 127}, {E_VOLUME, 0, 127}, {E_AVEL, 0, 127}, {E_AMD, 0, 127},
    {E_PEG_ATK, 0, 127}, {E_LFO2_WAVE, 0, 20}, {E_FM_ALGO, 0, 3}};
int32_t feg_param_get(const pat_t *p, uint32_t id)   /* a value as the tracks keep it: 0..255 over the range */
{
    int32_t v;
    if (!id || id > 64u) return -1;
    if (id < 60u) {
        v = FEGP[id].two ? get2(p->el + FEGP[id].at) : p->el[FEGP[id].at];
        return FEGP[id].max == 127u ? v * 2 : v;
    }
    v = id == 60u ? p->balance : id == 61u ? p->fx_param : id == 62u ? p->part[0][M_SEND] : id == 63u ? p->part[0][M_PAN] : p->part[0][M_VOL];
    return v * 2;
}
void feg_param_set(pat_t *p, uint32_t id, int32_t v)   /* p 0: the voice as it plays, not the pattern */
{
    uint8_t *e = p ? p->el : L;
    if (!id || id > 64u) return;
    v = clamp(v, 0, 255);
    if (id < 60u) {
        if (FEGP[id].two) { put2(e + FEGP[id].at, v); return; }
        if (FEGP[id].max == 127u) v >>= 1;
        e[FEGP[id].at] = (uint8_t)(v > FEGP[id].max ? FEGP[id].max : v);
        return;
    }
    if (!p) {
        float f = (float)v * 0.5f;
        if (id == 60u) LP.bal = f; else if (id == 61u) LP.fxp = f; else if (id == 62u) LP.send = f; else if (id == 63u) LP.pan = f; else LP.vol = f;
        return;
    }
    v >>= 1;
    if (id == 60u) p->balance = (uint8_t)v; else if (id == 61u) p->fx_param = (uint8_t)v;
    else p->part[0][id == 62u ? M_SEND : id == 63u ? M_PAN : M_VOL] = (uint8_t)v;
}

/* the scenes: 24 values each (table <1-5>), mixed into the voice */
static const struct { uint8_t s, e, two; } SCM[] = {
    {S_LFO1, E_LFO1_SPD, 1}, {S_AA, E_AA, 0}, {S_AD, E_AD, 0}, {S_AS, E_AS, 0}, {S_AR, E_AR, 0}, {S_FA, E_FA, 0}, {S_FD, E_FD, 0},
    {S_FS, E_FS, 0}, {S_FR, E_FR, 0}, {S_PORTA, E_PORTA, 0}, {S_SYNCP, E_SYNC_PITCH, 0}, {S_FMD, E_FM_DEPTH, 0},
    {S_NOISE, E_NOISE, 0}, {S_CUT, E_CUTOFF, 0}, {S_RES, E_RESO, 0}, {S_FEGD, E_FEGD, 1}};
void scene_apply(pat_t *p, uint32_t x)
{
    uint32_t i;
    const uint8_t *a = p->sc[0], *b = p->sc[1];
#define MIXS(k) ((uint8_t)((a[k] * (127u - x) + b[k] * x + 63u) / 127u))
    x = x > 127u ? 127u : x;
    for (i = 0; i < sizeof SCM / sizeof SCM[0]; i++) {
        uint32_t s = SCM[i].s;
        if (SCM[i].two) put2(p->el + SCM[i].e, (get2(a + s) * (int32_t)(127u - x) + get2(b + s) * (int32_t)x + 63) / 127);
        else p->el[SCM[i].e] = MIXS(s);
    }
    p->el[E_FTYPE] = x < 64u ? a[S_FTYPE] : b[S_FTYPE];
    p->balance = MIXS(S_BAL);
    p->part[0][M_VOL] = MIXS(S_VOL); p->part[0][M_PAN] = MIXS(S_PAN); p->part[0][M_SEND] = MIXS(S_SEND);
    p->fx_param = MIXS(S_FXP);
    p->scene = (uint8_t)x;
}
void scene_store(pat_t *p, uint32_t n)
{
    uint32_t i;
    uint8_t *a = p->sc[n & 1u];
    for (i = 0; i < sizeof SCM / sizeof SCM[0]; i++) {
        a[SCM[i].s] = p->el[SCM[i].e];
        if (SCM[i].two) a[SCM[i].s + 1u] = p->el[SCM[i].e + 1u];
    }
    a[S_FTYPE] = p->el[E_FTYPE];
    a[S_BAL] = p->balance; a[S_VOL] = p->part[0][M_VOL]; a[S_PAN] = p->part[0][M_PAN]; a[S_SEND] = p->part[0][M_SEND];
    a[S_FXP] = p->fx_param;
}

/* recording: a key, to the step it fell nearest; a knob, along a Free EG track */
static uint8_t rk_id; static uint32_t rk_last;
static uint8_t rec_n[8]; static float rec_t0[8]; static uint8_t rec_st[8];
void eng_rec_knob(uint32_t id) { rk_id = (uint8_t)id; }
static void ov_take(void)                /* what a Song's measure sets over its pattern */
{
    if (eng_ov.on & 1u) P.bpm10 = eng_ov.bpm10;
    if (eng_ov.on & 2u) P.gate = eng_ov.gate;
    if (eng_ov.on & 4u) P.beat = eng_ov.beat;
    if (eng_ov.on & 8u) P.swing = eng_ov.swing;
    if (eng_ov.on & 16u) P.reverse = eng_ov.reverse;
    if (eng_ov.on & 32u) P.mute = eng_ov.mute;
    if (eng_ov.on & 64u) eng_pitch = eng_ov.pitch;
}
static void next_take(int ext)
{
    uint16_t b = P.bpm10;
    eng_fresh = eng_next_ready != 2u;
    if (eng_fresh) P = P_next;
    ov_take();
    if (ext) P.bpm10 = b;
    eng_next_ready = 0;
    eng_loaded++;
}
static void rec_note(uint32_t t, uint32_t note, uint32_t vel, uint32_t len)
{
    uint8_t *q = P.seq[t];
    uint32_t k, i;
    if (vel) {
        k = (uint32_t)(sq.pos + 0.5f) % len;
        q[Q_NOTE + k] = (uint8_t)(t ? (note > 120u ? 120u : note) : note);
        q[Q_VEL + k] = (uint8_t)vel;
        q[Q_MUTE + k] = 0;
        q[Q_GATEL + k] = 0x3C; q[Q_GATEH + k] = 0;
        for (i = 0; i < 7u && rec_st[i]; i++) {}
        rec_st[i] = (uint8_t)(k + 1u); rec_n[i] = (uint8_t)note; rec_t0[i] = sq.bars * (float)len;
    } else
        for (i = 0; i < 8u; i++)
            if (rec_st[i] && rec_n[i] == note) {
                uint32_t g = (uint32_t)fm_clampf((sq.bars * (float)len - rec_t0[i]) * 64.0f, 6.0f, 1023.0f);
                k = rec_st[i] - 1u;
                q[Q_GATEL + k] = (uint8_t)(g & 127u); q[Q_GATEH + k] = (uint8_t)(g >> 7);
                rec_st[i] = 0;
                break;
            }
}

static void seq_tick(void)
{
    uint32_t len = P.beat == 8u || P.beat == 12u ? P.beat : 16u, t, j;
    float bpm = (float)P.bpm10 * 0.1f, spt, tps;
    int ext = 0;
    /* an outside clock: its tempo, and the place it has got to, which ours is drawn towards */
    if (sq.ext_n != sq.ext_seen) {
        sq.ext_seen = sq.ext_n;
        if (EV.playing && sq.ext_per > 0.0f && !sq.start) {
            float e = (float)(sq.ext_n - 1u) * (1.0f / 96.0f) - sq.tot;
            if (fm_fabsf(e) < 0.25f) { sq.tot += 0.12f * e; sq.pos += 0.12f * e * (float)len; }
        }
    }
    if (sq.ext_t < TPS) sq.ext_t += 1.0f; else sq.ext_per = 0.0f;
    if (sq.ext_per > 0.0f) { bpm = 60.0f * TPS / (sq.ext_per * 24.0f); ext = 1; }
    EV.clock_ext = (uint8_t)ext;
    EV.bpm10 = (uint32_t)(bpm * 10.0f + 0.5f);
    spt = bpm * (1.0f / 240.0f) * (float)len / TPS;   /* steps a tick: a bar is always four beats */
    if (sq.mul > 0.0f && !ext) spt *= sq.mul;
    tps = 1.0f / spt;
    if (!ext) {                          /* our clock, 24 a beat */
        sq.clk += bpm * 24.0f / 60.0f / TPS;
        if (sq.clk >= 1.0f) { sq.clk -= 1.0f; eng_clock_out++; }
    }
    if (eng_next_ready == 4u) { next_take(0); sq.start = 1; }   /* a Song, from where it is asked to begin */
    if (sq.stop) { sq.stop = 0; sq.lead = sq.mul = 0.0f; sq.mul_ask = 0; EV.lead = 0; EV.playing = 0; EV.rec = 0; all_off(); for (t = 0; t < 4u; t++) for (j = 0; j < 4u; j++) { if (sq.off[t][j] > 0.0f) mo(t, sq.offn[t][j], 0); sq.off[t][j] = 0.0f; } }
    if (sq.start || (sq.top && EV.playing)) {
        if (sq.start) {
            sq.bars = sq.tot = 0.0f; EV.bar = 0; sq.clk = 0.99f;
            if ((eng_rec_on || eng_feg_rec) && eng_lead && !ext && !EV.playing) { sq.lead = (float)eng_lead; sq.lead_b = 255; }   /* counted in */
        }
        sq.start = sq.top = 0;
        sq.pos = 0.0f; sq.next = 0; EV.playing = 1; sq.roll_n = 0; sq.mul = 0.0f;
    }
    if (EV.playing && sq.lead > 0.0f) {
        uint32_t b = (uint32_t)(((float)eng_lead - sq.lead) * 4.0f + 0.0001f);
        if (b != sq.lead_b) { sq.lead_b = (uint8_t)b; click((b & 3u) == 0); }
        sq.lead -= bpm * (1.0f / 240.0f) / TPS;
        EV.lead = (uint8_t)(1.0f + sq.lead * 4.0f);
        if (sq.lead <= 0.0f) { sq.lead = 0.0f; EV.lead = 0; }
    }
    for (t = 0; t < 4u; t++)             /* gates that end */
        for (j = 0; j < 4u; j++)
            if (sq.off[t][j] > 0.0f && (sq.off[t][j] -= 1.0f) <= 0.0f) {
                if (t) drum_off(t); else synth_off(sq.offn[0][j]);
                mo(t, sq.offn[t][j], 0);
            }
    if (EV.playing && sq.lead <= 0.0f) {
        uint32_t tr = 15u;
        if (eng_roll_n && !sq.roll_n) { sq.roll_n = eng_roll_n; sq.roll_at = (int32_t)(sq.next ? sq.next - 1u : 0u); sq.roll_pos = 0.0f; sq.roll_next = 0; }
        if (!eng_roll_n) sq.roll_n = 0;
        EV.roll = sq.roll_n;
        if (sq.roll_n) {                 /* the synth track goes round a few steps, the rhythm on */
            tr = 14u;
            while (sq.roll_next < sq.roll_n && sq.roll_pos >= (float)sq.roll_next)
                play_step(((uint32_t)sq.roll_at + sq.roll_next++) % len, len, tps, 1u);
            sq.roll_pos += spt;
            if (sq.roll_pos >= (float)sq.roll_n) { sq.roll_pos -= (float)sq.roll_n; sq.roll_next = 0; }
        }
        while (sq.next < len && sq.pos >= step_time(sq.next, len)) {
            EV.step = (uint8_t)(P.reverse ? len - 1u - sq.next : sq.next);
            play_step(sq.next++, len, tps, tr);
        }
        sq.pos += spt;
        sq.bars += spt / (float)len;
        sq.tot += spt / (float)len;
        if (sq.mul > 0.0f) {             /* half: the first half of it in a bar's time; double: twice through */
            sq.mul_t -= spt / (float)len / sq.mul;
            if (sq.mul_t <= 0.5f * spt / (float)len) { if (sq.mul < 1.0f) sq.pos = (float)len; sq.mul = 0.0f; }
        }
        if (sq.pos >= (float)len) {
            sq.pos = fm_maxf(sq.pos - (float)len, 0.0f);
            sq.next = 0;
            if (!(sq.mul > 1.0f && sq.mul_t > 0.25f)) {   /* (not between the two fast ones) */
                if (sq.mul_ask && !ext) { sq.mul = sq.mul_ask == 2u ? 2.0f : 0.5f; sq.mul_t = 1.0f; }
                sq.mul_ask = 0;
                EV.bar++;
                if (eng_next_ready == 3u) { eng_next_ready = 0; eng_fresh = 0; eng_loaded++; sq.stop = 1; }   /* a Song's end */
                else if (eng_next_ready) { if (eng_next_ready != 2u) sq.bars = 0.0f; next_take(ext); }   /* the pattern asked for, from the top */
            }
        }
    } else if (!EV.playing && eng_next_ready) next_take(0);
    /* keys and MIDI */
    while (evr != evw) {
        uint32_t e = evq[evr & 63u], tk = e >> 16 & 3u, n = e >> 8 & 127u, v = e & 127u;
        evr++;
        if (tk == 0u) { if (v) synth_on(n, v); else synth_off(n); }
        else if (v) drum_on(tk, n, (float)v * (1.0f / 127.0f), 0);
        else drum_off(tk);
        if (eng_rec_on && EV.playing && sq.lead < 0.5f / (float)len) rec_note(tk, n, v, len);   /* (a hair before the one is on it) */
        if (tk == 0u && v && !EV.playing && P.feg_trig != 3u) sq.bars = 0.0f;
    }
    EV.rec = eng_rec_on;
}

/* ------------------------------------------------------------------ render --- */
static float vbus[2][CT];
static void voices_job(uint32_t half)    /* 0: voices 0, 1 and the drums; 1: voices 2, 3, 4 */
{
    uint32_t i;
    float *o = vbus[half];
    for (i = 0; i < CT; i++) o[i] = 0.0f;
    if (half) { for (i = 2; i < NV; i++) if (V[i].on) voice_tick(&V[i], o); }
    else { for (i = 0; i < 2u; i++) if (V[i].on) voice_tick(&V[i], o); drums_tick(); }
}

/* a matrix parameter's number -> the Free EG's for the same thing (0: the matrix alone has it) */
static const uint8_t MP2F[47] = {0, 0, 0, 0, 1, 2, 4, 6, 7, 8, 10, 11, 14, 18, 19, 20, 21, 22, 24, 26, 27, 28, 29, 30, 32, 33, 34, 35, 36, 37, 38, 39, 40,
                                 41, 43, 44, 45, 48, 49, 50, 51, 52, 53, 54, 56, 0, 57};
static void live_read(void)              /* the pattern's voice, once a tick, before the Free EG */
{
    uint32_t i;
    for (i = 0; i < E_SIZE; i++) L[i] = P.el[i];
    LP.bal = (float)P.balance; LP.fxp = (float)P.fx_param; LP.send = (float)P.part[0][M_SEND];
    LP.pan = (float)P.part[0][M_PAN]; LP.vol = (float)P.part[0][M_VOL];
    nmx = 0;
    for (i = 0; i < 15u; i++) {
        const uint8_t *s = L + E_MTX + 3u * i;
        if (s[0] && s[0] < 116u && s[1] && s[2] == 64u) {   /* depth 0 is "direct": the controller is the value */
            if ((ctl_seen[s[0] >> 5] >> (s[0] & 31u) & 1u) && s[1] < 47u && MP2F[s[1]]) feg_param_set(0, MP2F[s[1]], (int32_t)(ctl[s[0]] * 255.0f + 0.5f));
        } else if (s[0] && s[0] < 116u && s[1]) { mx[nmx].src = s[0]; mx[nmx].prm = s[1]; mx[nmx++].d = (float)s[2] - 64.0f; }
    }
}
static inline float lv7(float v) { v *= 1.0f / 127.0f; return v * v; }

#define ROOM 0.46f                       /* room for the drums' heads: recordings have 14 dB of it. What goes over all the same, the limiter turns down (out.h) */
static uint32_t scw;
void eng_render(int32_t *lr, uint32_t n, uint32_t master)
{
    static float gm, sl, sr_, wetg[4];
    static out_t out; static warm_t warm; static float dcl, dcr;
    const float gu = 8388607.0f;
    uint32_t f, i, t;
    float gt = (float)master * (8388607.0f / 4096.0f);
    for (f = 0; f < n; f += CT) {
        float syn[CT], sl_[CT], sr2[CT], xl[CT], xr[CT], ol[CT], or_[CT], bal, l1, l2, kk, pl, pr, v;
        uint32_t key, act = 0, ins;
        live_read();
        seq_tick();
        /* the Free EG: with the pattern, or a key when nothing plays */
        if (!EV.playing) sq.bars += (float)EV.bpm10 * (0.1f / 240.0f) / TPS;
        feg_tick(sq.bars);
        if (eng_feg_rec && EV.playing) {
            uint32_t at = (uint32_t)(sq.fegpos * (float)FEG_N), k;
            if (at > FEG_N - 1u) at = FEG_N - 1u;
            if (at != rk_last) {
                for (k = 0; k < 4u; k++)
                    if ((eng_feg_rec >> k & 1u) && P.feg_prm[k]) P.feg[k][at] = (uint8_t)feg_param_get(&P, P.feg_prm[k]);
                rk_last = at;
            }
            for (k = 0; k < 4u; k++)     /* heard as it is turned */
                if ((eng_feg_rec >> k & 1u) && P.feg_prm[k]) feg_param_set(0, P.feg_prm[k], feg_param_get(&P, P.feg_prm[k]));
        }
        /* smoothed controls */
        bal = (LP.bal - 64.0f) * (LP.bal < 64.0f ? 1.0f / 64.0f : 1.0f / 63.0f);
        l1 = lv7(u7(E_LVL1)); l2 = lv7(u7(E_LVL2));
        kk = fm_maxf(l1, l2);
        if (bal > 0.0f) { l2 += (kk - l2) * bal; l1 *= 1.0f - bal; }
        else { l1 += (kk - l1) * -bal; l2 *= 1.0f + bal; }
#define SM(s, x, c) s += (c) * ((x) - s)
        SM(sm_l1, l1, 0.1f); SM(sm_l2, l2, 0.1f);
        SM(sm_cut, u7(E_CUTOFF), 0.12f); SM(sm_res, u7(E_RESO) - 25.0f, 0.12f);
        SM(sm_fegd, (float)get2(L + E_FEGD) - 128.0f, 0.12f);
        SM(sm_ring, lv7(u7(E_RING)) * 1.4f, 0.1f); SM(sm_noise, lv7(u7(E_NOISE)), 0.1f);
        SM(sm_vol, lv7(u7(E_VOLUME)) * 0.55f, 0.1f); SM(sm_hpf, u7(E_HPF), 0.1f); SM(sm_fb, lv7(u7(E_FEEDBACK)), 0.1f);
        if (!L[E_LFO_RESET]) { lfo_step(&gl1, lfo_hz((float)get2(L + E_LFO1_SPD))); lfo_step(&gl2, lfo_hz((float)get2(L + E_LFO2_SPD))); }
        for (i = 0; i < NV; i++) if (V[i].on) act |= 1u << i;
        EV.vmask = (uint8_t)act;
        if ((act & 0x1Cu) && eng_cpu2_run && eng_cpu2_run(voices_job, 1)) {
            voices_job(0);
            if (eng_cpu2_wait() != 0) voices_job(1);
        } else { voices_job(0); voices_job(1); }
        for (i = 0; i < CT; i++) syn[i] = vbus[0][i] + vbus[1][i];
        dist_tick(syn);
        eq_tick(syn);
        if (P.gain) for (i = 0; i < CT; i++) syn[i] *= P.gain == 1u ? 2.0f : 4.0f;
        for (i = 0; i < CT; i += 8u) eng_scope[scw++ & 127u] = f2s(syn[i]);
        /* the parts */
        pl = LP.pan < 1.0f ? 0.0f : (LP.pan - 64.0f) * (1.0f / 63.0f);
        pr = fm_minf(1.0f + pl, 1.0f); pl = fm_minf(1.0f - pl, 1.0f);
        v = lv7(LP.vol) * 1.2f;                    /* beside the rhythm as in recordings of the instrument: about as loud as all of it */
        SM(sl, v * pl, 0.1f); SM(sr_, v * pr, 0.1f);
        ins = P.fx_type != 0u;           /* flanger, phaser, amp: the amount fades the track into it; delay, reverb: a send */
        for (i = 0; i < CT; i++) { ol[i] = or_[i] = xl[i] = xr[i] = 0.0f; sl_[i] = syn[i] * sl; sr2[i] = syn[i] * sr_; }
        for (t = 0; t < 4u; t++) {
            const float *a = t ? dbus[t - 1u][0] : sl_, *b = t ? dbus[t - 1u][1] : sr2;
            float g = t ? lv7((float)P.part[t][M_VOL]) : 1.0f, w = (t ? (float)P.part[t][M_SEND] : LP.send) * (1.0f / 127.0f), d;
            SM(wetg[t], ins ? w : w * w, 0.1f);
            w = wetg[t];
            d = ins ? 1.0f - w : 1.0f;
            for (i = 0; i < CT; i++) {
                float p = a[i] * g, q = b[i] * g;
                xl[i] += p * w; xr[i] += q * w;
                ol[i] += p * d; or_[i] += q * d;
            }
        }
        key = (uint32_t)P.fx_type << 4 | P.fx_var;
        if (key != fx.key) {             /* another effect: its memory clean */
            for (i = 0; i < FXN / 2u; i++) FXM.f[i] = 0.0f;
            for (i = 0; i < sizeof fx / 4u; i++) ((uint32_t *)&fx)[i] = 0;
            fx.key = key;
        }
        switch (P.fx_type) {
        case 0: if (P.fx_var < 3u) fx_delay(xl, xr, ol, or_, P.fx_var); else fx_reverb(xl, xr, ol, or_); break;
        case 1: fx_mod(xl, xr, ol, or_, P.fx_var); break;
        case 2: fx_phaser(xl, xr, ol, or_, P.fx_var); break;
        default: fx_amp(xl, xr, ol, or_, P.fx_var); break;
        }
        if (sq.cl_a > 0.001f) for (i = 0; i < CT; i++) {
            float c = sq.cl_a * fm_sin_turns(sq.cl_ph);
            sq.cl_ph += sq.cl_inc; if (sq.cl_ph >= 1.0f) sq.cl_ph -= 1.0f;
            sq.cl_a *= 0.9982f; ol[i] += c; or_[i] += c;
        }
        if (!eng_dry) { for (i = 0; i < CT; i++) syn[i] *= sl > sr_ ? sl : sr_; room_tick(syn, ol, or_, CT, 0.30f, L[E_DSW] ? 0.13f : 0.22f); warm_run(&warm, ol, or_, CT, WARM); }
        for (i = 0; i < CT; i++) { dcl += (ol[i] - dcl) * 0.00057f; ol[i] -= dcl; dcr += (or_[i] - dcr) * 0.00057f; or_[i] -= dcr; }    /* no offset (4 Hz): narrow pulses have one, and it ticked at every start and stop */
        dcl = fm_flush(dcl); dcr = fm_flush(dcr);
        out_run(&out, ol, or_, CT, ROOM);
        if (eng_usb) for (i = 0; i < CT; i++) { *eng_usb++ = (int32_t)(ol[i] * eng_usb_gain * gu); *eng_usb++ = (int32_t)(or_[i] * eng_usb_gain * gu); }      /* the cable never has the loudspeaker's voicing */
        spk_run(ol, or_, CT, eng_voiced);
        for (i = 0; i < CT; i++) {
            SM(gm, gt, 0.004f);
            *lr++ = (int32_t)(ol[i] * gm);
            *lr++ = (int32_t)(or_[i] * gm);
        }
    }
}

void eng_panic(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) V[i].on = 0;
    for (i = 0; i < ND; i++) D[i].p = 0;
    nheld = 0;
    EV.playing = 0;
}

void pat_default(pat_t *p)               /* the documented defaults */
{
    static const uint8_t DEF[E_SIZE] = {
        [E_PBUP] = 0x42, [E_PBDN] = 0x3E, [E_PEG_DEPTH] = 0x40, [E_PEG_SW] = 3, [E_PORTA] = 0, [E_LFO1_SPD + 1] = 0x53,
        [E_LFO2_SPD + 1] = 0x1F, [E_SYNC_PITCH] = 0x40, [E_SYNC_DEPTH] = 0x40, [E_SYNC_SW] = 3, [E_FM_DEPTH] = 0x40,
        [E_COARSE1] = 0x40, [E_FINE1] = 0x40, [E_EDGE1] = 100, [E_PW1] = 0x40, [E_PWMD1] = 0x40, [E_PWMS1] = 4, [E_PMD1] = 1,
        [E_COARSE2] = 0x40, [E_FINE2] = 0x40, [E_EDGE2] = 127, [E_PW2] = 0x40, [E_PWMD2] = 0x40, [E_PWMS2] = 4, [E_PMD2] = 1,
        [E_LVL1] = 127, [E_FD] = 64, [E_FS] = 127, [E_FR] = 85, [E_CUTOFF] = 100, [E_RESO] = 25, [E_FEGD] = 1, [E_FEGD + 1] = 0x20,
        [E_FVEL] = 0x40, [E_KTRK] = 0x40, [E_FMD] = 0x40, [E_AD] = 64, [E_AS] = 127, [E_AR] = 36, [E_VOLUME] = 105, [E_AVEL] = 0x40,
        [E_AMD] = 0x40, [E_DWET] = 1, [E_DSW] = 0, [E_OCT] = 0x40, [E_LFO2_WAVE] = 5, [E_FM_ALGO] = 3};
    static const uint8_t EQD[7] = {0x11, 0x40, 0x28, 0x40, 0x0A, 0x34, 0x40};
    uint8_t *b = (uint8_t *)p;
    uint32_t i, t;
    for (i = 0; i < sizeof *p; i++) b[i] = 0;
    p->magic = PAT_MAGIC;
    for (i = 0; i < 10u; i++) p->name[i] = "INIT      "[i];
    p->uni_det = 6; p->beat = 16; p->swing = 50; p->bpm10 = 1200; p->gate = 100;
    p->drive = 50; p->amp = 1; p->dlpf = 0x30; p->dlevel = 60;
    for (i = 0; i < 7u; i++) p->eq[i] = EQD[i];
    p->feg_trig = 3; p->feg_loop = 1; p->feg_len = 5;
    p->balance = 64;
    for (i = 0; i < E_SIZE; i++) p->el[i] = DEF[i];
    for (i = 0; i < 15u; i++) p->el[E_MTX + 3u * i + 2u] = 0x40;
    for (t = 0; t < 4u; t++) {
        uint8_t *q = p->seq[t];
        static const uint8_t VOL[4] = {100, 121, 91, 116}, SND[4] = {60, 50, 73, 63};   /* a bass drum that small speakers give back too, a hat, a snare: beside each other as in the factory's */
        p->part[t][M_VOL] = VOL[t]; p->part[t][M_PAN] = 64; p->part[t][M_CUT] = 64; p->part[t][M_RES] = 64;
        q[Q_UNIT] = 7; q[Q_LEN] = 16;
        for (i = 0; i < 16u; i++) { q[Q_NOTE + i] = SND[t]; q[Q_VEL + i] = t ? 112 : 100; q[Q_GATEL + i] = t ? 0x3F : 0x3C; q[Q_GATEH + i] = t ? 1 : 0; q[Q_MUTE + i] = 1; }
    }
    scene_store(p, 0);
    scene_store(p, 1);
}

void eng_init(void)
{
    uint32_t i;
    pat_default(&P);
    for (i = 0; i < E_SIZE; i++) L[i] = P.el[i];
    fx.key = 0xFFFFu;
    for (i = 0; i < NV; i++) V[i].nseed = 77u + i;
    EV.bpm10 = P.bpm10;
}
