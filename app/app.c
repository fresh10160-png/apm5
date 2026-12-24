/* SPDX-License-Identifier: MPL-2.0 */
/* APM-5: the panel, the screen, MIDI and the patterns in flash, around dsp/engine.c. Part of the unity build. */
#include "dsp/engine.h"
#include "patterns.h"
#include "fastmath.h"

#define NFACT ((uint32_t)(sizeof FACT / sizeof FACT[0]))
#define NPAT (NFACT + NUSER)

/* -------------------------------------------------------------- parameters --- */
enum { K_NONE, K_EL, K_EL2, K_PAT, K_PART, K_FX, K_BPM, K_GATE, K_MTX, K_SET };
enum { F_NUM, F_SGN, F_SG2, F_RES, F_WAVE1, F_WAVE2, F_LFO, F_SRC, F_FM2, F_PWS, F_SYNC, F_VSW, F_FT, F_KEY, F_ON, F_AMP, F_HZ,
       F_FXT, F_PAN, F_MS, F_MP, F_FEG, F_LEN, F_LOOP, F_TRIG, F_BPM, F_PCT, F_FMA, F_DW, F_GAIN, F_POR, F_EQG, F_OCT, F_Q, F_DIR,
       F_ROLL, F_TRK, F_SPK, F_ASG, F_SW };
typedef struct { const char *nm; uint8_t kind; uint16_t at; uint8_t lo; uint16_t hi; uint8_t fmt, feg; } prm_t;
#define EL(n, a, lo, hi, f, g) {n, K_EL, a, lo, hi, f, g}
#define E7(n, a, f, g) {n, K_EL, a, 0, 127, f, g}
#define PO(m) ((uint16_t)__builtin_offsetof(pat_t, m))
#define PT(n, m, lo, hi, f) {n, K_PAT, PO(m), lo, hi, f, 0}
static struct { uint32_t magic; uint8_t speaker, vel, sync_out, rsv[5]; } set;
static uint8_t cur_trk;                  /* the track the panel is on: 0 the synth, 1..3 */

static const prm_t PRM[] = {
    /* 0  home */
    E7("CUTOFF", E_CUTOFF, F_NUM, 43), EL("RESO", E_RESO, 13, 127, F_RES, 44), {"FEG DEP", K_EL2, E_FEGD, 0, 255, F_SG2, 45}, PT("VCO 1/2", balance, 0, 127, F_SGN),
    E7("FM DEP", E_FM_DEPTH, F_SGN, 14), E7("SYNC PIT", E_SYNC_PITCH, F_SGN, 10), E7("NOISE", E_NOISE, F_NUM, 36), E7("PORTA", E_PORTA, F_NUM, 4),
    {"SYNTH", K_PART, 0 * 8 + M_VOL, 0, 127, F_NUM, 64}, {"RHY 1", K_PART, 1 * 8 + M_VOL, 0, 127, F_NUM, 0}, {"RHY 2", K_PART, 2 * 8 + M_VOL, 0, 127, F_NUM, 0}, {"RHY 3", K_PART, 3 * 8 + M_VOL, 0, 127, F_NUM, 0},
    /* 12 effect */
    {"TYPE", K_FX, 0, 0, 12, F_FXT, 0}, PT("PARAM", fx_param, 0, 127, F_NUM), {"SYNTH", K_PART, 0 * 8 + M_SEND, 0, 127, F_NUM, 62}, {"PAN", K_PART, 0 * 8 + M_PAN, 1, 127, F_PAN, 63},
    {"RHY 1", K_PART, 1 * 8 + M_SEND, 0, 127, F_NUM, 0}, {"RHY 2", K_PART, 2 * 8 + M_SEND, 0, 127, F_NUM, 0}, {"RHY 3", K_PART, 3 * 8 + M_SEND, 0, 127, F_NUM, 0}, {0, 0, 0, 0, 0, 0, 0},
    EL("DIST", E_DSW, 0, 1, F_ON, 0), EL("DRY/WET", E_DWET, 1, 127, F_DW, 0), PT("DRIVE", drive, 0, 100, F_NUM), PT("AMP", amp, 0, 3, F_AMP),
    PT("LPF", dlpf, 0x22, 0x3C, F_HZ), PT("LEVEL", dlevel, 0, 100, F_NUM), PT("GAIN", gain, 0, 2, F_GAIN), {0, 0, 0, 0, 0, 0, 0},
    PT("LOW F", eq[0], 4, 0x28, F_HZ), PT("LOW", eq[1], 0x34, 0x4C, F_EQG), PT("MID F", eq[2], 0x0E, 0x36, F_HZ), PT("MID", eq[3], 0x34, 0x4C, F_EQG),
    PT("MID Q", eq[4], 10, 120, F_Q), PT("HIGH F", eq[5], 0x1C, 0x3A, F_HZ), PT("HIGH", eq[6], 0x34, 0x4C, F_EQG), {0, 0, 0, 0, 0, 0, 0},
    /* 36 envelopes */
    E7("ATTACK", E_AA, F_NUM, 49), E7("DECAY", E_AD, F_NUM, 50), E7("SUSTAIN", E_AS, F_NUM, 51), E7("RELEASE", E_AR, F_NUM, 52),
    E7("ATTACK", E_FA, F_NUM, 37), E7("DECAY", E_FD, F_NUM, 38), E7("SUSTAIN", E_FS, F_NUM, 39), E7("RELEASE", E_FR, F_NUM, 40),
    E7("ATTACK", E_PEG_ATK, F_NUM, 57), E7("DECAY", E_PEG_DEC, F_NUM, 1), E7("DEPTH", E_PEG_DEPTH, F_SGN, 2), EL("TO", E_PEG_SW, 1, 3, F_VSW, 3),
    {"FEG DEP", K_EL2, E_FEGD, 0, 255, F_SG2, 45}, E7("FEG VEL", E_FVEL, F_SGN, 46), E7("AEG VEL", E_AVEL, F_SGN, 55), E7("VOLUME", E_VOLUME, F_NUM, 54),
    /* 52 LFO */
    {"SPEED", K_EL2, E_LFO1_SPD, 0, 255, F_NUM, 6}, EL("WAVE", E_LFO1_WAVE, 0, 20, F_LFO, 5), E7("DELAY", E_LFO1_DELAY, F_NUM, 7), EL("RESET", E_LFO_RESET, 0, 1, F_ON, 0),
    E7("AMP", E_AMD, F_SGN, 56), E7("FILTER", E_FMD, F_SGN, 48), {"PITCH 1", K_EL2, E_PMD1, 1, 255, F_SG2, 24}, {"PITCH 2", K_EL2, E_PMD2, 1, 255, F_SG2, 32},
    {"SPEED", K_EL2, E_LFO2_SPD, 0, 255, F_NUM, 8}, EL("WAVE", E_LFO2_WAVE, 0, 20, F_LFO, 58), EL("LFO2 TO", E_LFO_ASSIGN, 0, 15, F_ASG, 0), {0, 0, 0, 0, 0, 0, 0},
    /* 64 edit */
    EL("WAVE", E_WAVE1, 0, 6, F_WAVE1, 17), E7("EDGE", E_EDGE1, F_NUM, 20), E7("PW", E_PW1, F_NUM, 21), E7("PWM", E_PWMD1, F_SGN, 22),
    E7("COARSE", E_COARSE1, F_SGN, 18), EL("FINE", E_FINE1, 0x0E, 0x72, F_SGN, 19), EL("PWM SRC", E_PWMS1, 0, 7, F_PWS, 23), EL("OCTAVE", E_OCT, 0x3E, 0x42, F_SGN, 0),
    EL("WAVE", E_WAVE2, 0, 5, F_WAVE2, 25), E7("EDGE", E_EDGE2, F_NUM, 28), E7("PW", E_PW2, F_NUM, 29), E7("PWM", E_PWMD2, F_SGN, 30),
    E7("COARSE", E_COARSE2, F_SGN, 26), EL("FINE", E_FINE2, 0x0E, 0x72, F_SGN, 27), EL("PWM SRC", E_PWMS2, 0, 7, F_PWS, 31), {0, 0, 0, 0, 0, 0, 0},
    EL("SYNC", E_SYNC, 0, 2, F_SYNC, 9), E7("PITCH", E_SYNC_PITCH, F_SGN, 10), E7("DEPTH", E_SYNC_DEPTH, F_SGN, 11), EL("SOURCE", E_SYNC_SRC, 0, 4, F_SRC, 12),
    E7("DEPTH", E_FM_DEPTH, F_SGN, 14), EL("DEP SRC", E_FM_SRC1, 0, 4, F_SRC, 15), EL("SOURCE", E_FM_SRC2, 0, 7, F_FM2, 16), EL("ALGO", E_FM_ALGO, 1, 3, F_FMA, 59),
    E7("VCO 1", E_LVL1, F_NUM, 33), E7("VCO 2", E_LVL2, F_NUM, 34), E7("RING", E_RING, F_NUM, 35), E7("NOISE", E_NOISE, F_NUM, 36),
    EL("TYPE", E_FTYPE, 0, 5, F_FT, 42), E7("CUTOFF", E_CUTOFF, F_NUM, 43), EL("RESO", E_RESO, 13, 127, F_RES, 44), E7("HPF", E_HPF, F_NUM, 41),
    EL("KEY TRK", E_KTRK, 0x20, 0x7F, F_SGN, 47), E7("FEEDBK", E_FEEDBACK, F_NUM, 53), E7("VOLUME", E_VOLUME, F_NUM, 54), EL("PIT MOD", E_SYNC_SW, 1, 3, F_FMA, 13),
    EL("KEYS", E_KEYMODE, 0, 2, F_KEY, 0), PT("UNISON", uni, 0, 1, F_ON), PT("DETUNE", uni_det, 1, 32, F_NUM), EL("PORTA", E_PORTA_MODE, 0, 1, F_POR, 0),
    EL("BEND +", E_PBUP, 0x28, 0x58, F_SGN, 0), EL("BEND -", E_PBDN, 0x28, 0x58, F_SGN, 0), {0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0},
    {"SOURCE", K_MTX, 0, 0, 114, F_MS, 0}, {"PARAM", K_MTX, 1, 0, 46, F_MP, 0}, {"DEPTH", K_MTX, 2, 0, 127, F_SGN, 0}, {0, 0, 0, 0, 0, 0, 0},
    /* 112 global */
    {"BPM", K_BPM, 0, 0, 0, F_BPM, 0}, PT("SWING", swing, 50, 83, F_PCT), PT("BEAT", beat, 8, 16, F_NUM), {"GATE", K_GATE, 0, 1, 200, F_PCT, 0},
    PT("PLAY", reverse, 0, 1, F_DIR), {"CLK OUT", K_SET, 2, 0, 1, F_ON, 0}, {"SPEAKER", K_SET, 0, 0, 2, F_SPK, 0}, {"TOUCH", K_SET, 1, 0, 127, F_SW, 0},
    {"CUT R1", K_PART, 1 * 8 + M_CUT, 0, 127, F_SGN, 0}, {"CUT R2", K_PART, 2 * 8 + M_CUT, 0, 127, F_SGN, 0}, {"CUT R3", K_PART, 3 * 8 + M_CUT, 0, 127, F_SGN, 0}, {0, 0, 0, 0, 0, 0, 0},
    {"RES R1", K_PART, 1 * 8 + M_RES, 0, 127, F_SGN, 0}, {"RES R2", K_PART, 2 * 8 + M_RES, 0, 127, F_SGN, 0}, {"RES R3", K_PART, 3 * 8 + M_RES, 0, 127, F_SGN, 0}, {0, 0, 0, 0, 0, 0, 0},
    {"PAN R1", K_PART, 1 * 8 + M_PAN, 0, 127, F_PAN, 0}, {"PAN R2", K_PART, 2 * 8 + M_PAN, 0, 127, F_PAN, 0}, {"PAN R3", K_PART, 3 * 8 + M_PAN, 0, 127, F_PAN, 0}, {0, 0, 0, 0, 0, 0, 0},
    /* 132 Free EG */
    PT("TRACK 1", feg_prm[0], 0, 64, F_FEG), PT("TRACK 2", feg_prm[1], 0, 64, F_FEG), PT("TRACK 3", feg_prm[2], 0, 64, F_FEG), PT("TRACK 4", feg_prm[3], 0, 64, F_FEG),
    PT("1", feg_on[0], 0, 1, F_ON), PT("2", feg_on[1], 0, 1, F_ON), PT("3", feg_on[2], 0, 1, F_ON), PT("4", feg_on[3], 0, 1, F_ON),
    PT("LENGTH", feg_len, 2, 0x60, F_LEN), PT("LOOP", feg_loop, 0, 4, F_LOOP), PT("TRIGGER", feg_trig, 0, 3, F_TRIG), {0, 0, 0, 0, 0, 0, 0},
};
enum { G_SCOPE, G_AEG, G_FEG, G_VCF, G_LFO, G_FREE, G_NONE };
typedef struct { const char *nm; uint8_t p, g; } page_t;
static const page_t PAGES[] = {
    {"PERFORM", 0, G_SCOPE}, {"PERFORM", 4, G_SCOPE}, {"LEVELS", 8, G_SCOPE},
    {"EFFECT", 12, G_SCOPE}, {"EFFECT AMOUNT", 16, G_SCOPE}, {"DISTORTION", 20, G_SCOPE}, {"DISTORTION", 24, G_SCOPE}, {"EQ", 28, G_NONE}, {"EQ", 32, G_NONE},
    {"AMP EG", 36, G_AEG}, {"FILTER EG", 40, G_FEG}, {"PITCH EG", 44, G_NONE}, {"EG DEPTH", 48, G_FEG},
    {"LFO 1", 52, G_LFO}, {"LFO DEPTH", 56, G_LFO}, {"LFO 2", 60, G_LFO},
    {"VCO 1", 64, G_SCOPE}, {"VCO 1", 68, G_SCOPE}, {"VCO 2", 72, G_SCOPE}, {"VCO 2", 76, G_SCOPE}, {"SYNC", 80, G_SCOPE}, {"FM", 84, G_SCOPE},
    {"MIXER", 88, G_SCOPE}, {"FILTER", 92, G_VCF}, {"FILTER, AMP", 96, G_VCF}, {"KEYS", 100, G_NONE}, {"BEND", 104, G_NONE}, {"MATRIX", 108, G_NONE},
    {"PLAY", 112, G_SCOPE}, {"PLAY, SETUP", 116, G_NONE}, {"RHYTHM CUTOFF", 120, G_NONE}, {"RHYTHM RESO", 124, G_NONE}, {"RHYTHM PAN", 128, G_NONE},
    {"FREE EG", 132, G_FREE}, {"FREE EG ON", 136, G_FREE}, {"FREE EG PLAY", 140, G_FREE},
};
enum { S_HOME, S_FX, S_ENV, S_LFO, S_EDIT, S_GLO, S_FREE, NSEC };
static const uint8_t SEC_AT[NSEC + 1] = {0, 3, 9, 13, 16, 28, 33, 36};

/* ---------------------------------------------------------------------- UI state --- */
static struct {
    char msg[2][24];
    uint32_t msg_until, keys, btn, frame;
    uint8_t sec, page[NSEC], mtx, seq, step, redraw, dirty, saving, shift_used, black_held;
    uint8_t kstep, kedit;                /* a step key held, and whether a knob edited it */
    int32_t pat, want, slot;             /* the pattern playing, asked for, to save to */
    uint8_t name_at;
    int8_t oct;
    uint8_t knote[NKEYS], kon[NKEYS];
    uint32_t loaded, last_draw;
    uint8_t rk;                          /* the last knob: its column lit */
    uint32_t rk_t;
} ui;
static pat_t orig;                       /* the pattern as it was loaded: the knobs' marks */

static void cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static void itoa_(int32_t v, char *b)
{
    char t[12]; int n = 0; uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}
static void sgn(int32_t v, char *b) { if (v > 0) *b++ = '+'; itoa_(v, b); }
void app_say(const char *a, const char *b)
{
    uint32_t i;
    char t[48];
    for (i = 0; i < 23u && a && a[i]; i++) ui.msg[0][i] = a[i];
    ui.msg[0][i] = 0;
    for (i = 0; i < 23u && b && b[i]; i++) ui.msg[1][i] = b[i];
    ui.msg[1][i] = 0;
    ui.msg_until = plat_ms() + 1200u;
    ui.redraw = 1;
    if (ann_on()) { t[0] = 0; cat(t, ui.msg[0]); cat(t, " "); cat(t, ui.msg[1]); ann_say(t, 0, ANN_NOW); }
}

/* ---------------------------------------------------------------- patterns --- */
static void pat_name(int32_t n, char *b)
{
    char t[8];
    b[0] = n < (int32_t)NFACT ? 'P' : 'U'; b[1] = '.'; b[2] = 0;
    n = n < (int32_t)NFACT ? n + 1 : n - (int32_t)NFACT + 1;
    if (n < 100) cat(b, "0");
    if (n < 10) cat(b, "0");
    itoa_(n, t); cat(b, t);
}
static uint32_t pat_sum(const uint8_t *p) { uint32_t s = 0x811C9DC5u, i; for (i = 0; i < sizeof(pat_t); i++) s = (s ^ p[i]) * 16777619u; return s; }
static int user_ok(uint32_t s)
{
    const uint8_t *d = plat_data(USER_AT + s * 2048u);
    uint32_t c;
    if (!d || ((const pat_t *)d)->magic != PAT_MAGIC) return 0;
    c = (uint32_t)d[2044] | (uint32_t)d[2045] << 8 | (uint32_t)d[2046] << 16 | (uint32_t)d[2047] << 24;
    return c == pat_sum(d);
}
static void pat_read(int32_t n, pat_t *p)
{
    if (n < (int32_t)NFACT) {            /* a factory pattern: what differs from the default */
        const uint8_t *d = FACT_DATA + FACT[n];
        uint8_t *b = (uint8_t *)p;
        pat_default(p);
        for (;;) {
            uint32_t at = (uint32_t)d[0] | (uint32_t)d[1] << 8, k = d[2], i;
            if (at == 0xFFFFu) break;
            d += 3;
            for (i = 0; i < k; i++) b[at + i] = *d++;
        }
    } else if (user_ok((uint32_t)n - NFACT)) {
        const uint8_t *d = plat_data(USER_AT + ((uint32_t)n - NFACT) * 2048u);
        uint32_t i;
        for (i = 0; i < sizeof *p; i++) ((uint8_t *)p)[i] = d[i];
    } else pat_default(p);
}
static void pat_ask(int32_t n)           /* asked for: at the bar's end, or now when nothing plays */
{
    ui.want = n;
    eng_next_ready = 0;
    pat_read(n, &P_next);
    eng_next_ready = 1;
    ui.redraw = 1;
}
static uint8_t secbuf[4096];
static int pat_save(uint32_t s)
{
    uint32_t sec = USER_AT + (s & ~1u) * 2048u, i, c, at = (s & 1u) * 2048u;
    const uint8_t *d = plat_data(sec);
    if (!d) return -1;
    for (i = 0; i < 4096u; i++) secbuf[i] = d[i];
    for (i = 0; i < 2048u; i++) secbuf[at + i] = i < sizeof P ? ((const uint8_t *)&P)[i] : 0u;
    c = pat_sum(secbuf + at);
    for (i = 0; i < 4u; i++) secbuf[at + 2044u + i] = (uint8_t)(c >> (8u * i));
    if (plat_data_erase(sec)) return -1;
    for (i = 0; i < 4096u; i += 256u) if (plat_data_write(sec + i, secbuf + i, 256u)) return -1;
    return user_ok(s) ? 0 : -1;
}

/* ------------------------------------------------------------- parameter access --- */
static uint8_t *set_at(uint32_t i) { return i == 0 ? &set.speaker : i == 1 ? &set.vel : &set.sync_out; }
static int32_t prm_get(const pat_t *p, const prm_t *q)
{
    const uint8_t *b = (const uint8_t *)p;
    switch (q->kind) {
    case K_EL: return p->el[q->at];
    case K_EL2: return get2(p->el + q->at);
    case K_PAT: return b[q->at];
    case K_PART: return p->part[q->at >> 3][q->at & 7u];
    case K_FX: return p->fx_type ? 1 + p->fx_type * 3 + p->fx_var : p->fx_var;
    case K_BPM: return p->bpm10;
    case K_GATE: return p->gate;
    case K_MTX: return p->el[E_MTX + 3u * ui.mtx + q->at];
    case K_SET: return *set_at(q->at);
    default: return 0;
    }
}
static void prm_set(const prm_t *q, int32_t v)
{
    switch (q->kind) {
    case K_EL: P.el[q->at] = (uint8_t)v; break;
    case K_EL2: { uint32_t f = plat_lock(); put2(P.el + q->at, v); plat_unlock(f); } break;
    case K_PAT: ((uint8_t *)&P)[q->at] = (uint8_t)v; break;
    case K_PART: P.part[q->at >> 3][q->at & 7u] = (uint8_t)v; break;
    case K_FX: {
        static const uint8_t T[13] = {0x00, 0x01, 0x02, 0x03, 0x10, 0x11, 0x12, 0x20, 0x21, 0x22, 0x30, 0x31, 0x32};
        P.fx_type = T[v] >> 4; P.fx_var = T[v] & 15u; } break;
    case K_BPM: P.bpm10 = (uint16_t)v; break;
    case K_GATE: P.gate = (uint16_t)v; break;
    case K_MTX: P.el[E_MTX + 3u * ui.mtx + q->at] = (uint8_t)v; break;
    case K_SET: *set_at(q->at) = (uint8_t)v; break;
    default: break;
    }
}
static const char *const FEGN[65] = {"OFF", "PEG DEC", "PEG DEP", "PEG SW", "PORTA", "LFO1 WAV", "LFO1 SPD", "LFO1 DLY", "LFO2 SPD", "SYNC", "SYNC PIT",
    "SYNC DEP", "SYNC SRC", "SYNC SW", "FM DEP", "FM SRC1", "FM SRC2", "WAVE 1", "PITCH 1", "FINE 1", "EDGE 1", "PW 1", "PWM 1", "PWM1 SRC",
    "PMOD 1", "WAVE 2", "PITCH 2", "FINE 2", "EDGE 2", "PW 2", "PWM 2", "PWM2 SRC", "PMOD 2", "VCO 1", "VCO 2", "RING", "NOISE", "FEG ATK",
    "FEG DEC", "FEG SUS", "FEG REL", "HPF", "VCF TYPE", "CUTOFF", "RESO", "FEG DEP", "FEG VEL", "KEY TRK", "FIL MOD", "AEG ATK", "AEG DEC",
    "AEG SUS", "AEG REL", "FEEDBK", "VOLUME", "AEG VEL", "AMP MOD", "PEG ATK", "LFO2 WAV", "FM ALGO", "VCO 1/2", "FX PARAM", "FX WET", "PAN", "LEVEL"};
static const uint8_t MP2F[47] = {0, 0, 0, 0, 1, 2, 4, 6, 7, 8, 10, 11, 14, 18, 19, 20, 21, 22, 24, 26, 27, 28, 29, 30, 32, 33, 34, 35, 36, 37, 38, 39, 40,
                                 41, 43, 44, 45, 48, 49, 50, 51, 52, 53, 54, 56, 0, 57};
#define PICK(...) do { static const char *const N_[] = {__VA_ARGS__}; cat(b, (uint32_t)v < sizeof N_ / sizeof N_[0] ? N_[v] : "?"); } while (0)
static void prm_text(const prm_t *q, int32_t v, char *b)
{
    b[0] = 0;
    switch (q->fmt) {
    case F_SGN: sgn(v - 64, b); break;
    case F_SG2: sgn(v - 128, b); break;
    case F_RES: sgn(v - 25, b); break;
    case F_EQG: sgn(v - 64, b); break;
    case F_WAVE1:
        if (P.el[E_SYNC]) PICK("SAW", "PULSE", "INNER1", "INNER2", "INNER3", "SQUARE", "NOISE");
        else PICK("SAW", "PULSE", "SAW2", "MIX", "MULTI", "MULTI", "MULTI");
        break;
    case F_WAVE2: PICK("SAW", "PULSE", "SAW2", "MIX", "TRI", "SINE"); break;
    case F_LFO: PICK("SINE", "SIN +", "SIN ++", "S180 +", "S180 ++", "TRI", "TRI +", "TRI ++", "T180 +", "T180 ++", "SQUARE", "SQ ++", "SQ180 ++", "SAW DN", "S DN ++", "SAW UP", "S UP ++", "S/H", "S/H ++", "S/H 2", "S/H2 ++"); break;
    case F_SRC: PICK("FIXED", "PEG", "FEG", "LFO1", "LFO2"); break;
    case F_FM2: PICK("VCO2 F", "VCO1", "SUB", "PEG", "FEG", "LFO1", "LFO2", "VCO2"); break;
    case F_PWS: PICK("FIXED", "PEG", "FEG", "LFO1", "LFO2", "LFO2 P", "LFO2 F", "VCO"); break;
    case F_SYNC: PICK("OFF", "1 M-S", "2 TO 1"); break;
    case F_VSW: PICK("-", "VCO1", "VCO2", "BOTH"); break;
    case F_FT: PICK("24DB", "18DB", "12DB", "BPF", "HPF", "BEF"); break;
    case F_KEY: PICK("POLY", "MONO", "LEGATO"); break;
    case F_ON: PICK("OFF", "ON"); break;
    case F_AMP: PICK("OFF", "STACK", "COMBO", "TUBE"); break;
    case F_HZ:
        if (v >= 60) { cat(b, "THRU"); break; }
        { int32_t h = (int32_t)(20.0f * fm_exp2f((float)v / 6.0f)); char t[12]; if (h >= 1000) { itoa_(h / 1000, b); cat(b, "."); itoa_(h % 1000 / 100, t); cat(b, t); cat(b, "K"); } else itoa_(h, b); }
        break;
    case F_FXT: PICK("DELAY1", "DELAY2", "DELAY3", "REVERB", "FLANG1", "FLANG2", "CHORUS", "PHASE1", "PHASE2", "PHASE3", "AMP 1", "AMP 2", "AMP 3"); break;
    case F_PAN: if (!v) cat(b, "RND"); else if (v == 64) cat(b, "CTR"); else { char t[8]; cat(b, v < 64 ? "L" : "R"); itoa_(v < 64 ? 64 - v : v - 64, t); cat(b, t); } break;
    case F_MS:
        if (v >= 96 && v <= 106) { v -= 96; PICK("AFTER T", "BEND", "KEY TRK", "VELO", "KEY RND", "MOD WHL", "FOOT V", "FOOT C", "FOOT SW", "RIB X", "RIB Z"); }
        else if (!v) cat(b, "OFF");
        else { char t[8]; cat(b, v > 106 ? "KNOB " : "CC"); itoa_(v > 106 ? v - 106 : v, t); cat(b, t); }
        break;
    case F_MP: if (v == 0) cat(b, "OFF"); else if (v < 4) cat(b, v == 1 ? "TUNE" : v == 2 ? "BEND +" : "BEND -"); else if (v == 45) cat(b, "DIST"); else cat(b, FEGN[MP2F[v]]); break;
    case F_FEG: cat(b, v < 65 ? FEGN[v] : "?"); break;
    case F_LEN: if (v < 10) PICK("-", "-", "1/2", "1", "3/2", "2", "3", "4", "6", "8"); else { char t[8]; itoa_(v / 10, b); cat(b, "."); itoa_(v % 10, t); cat(b, t); cat(b, "S"); } break;
    case F_LOOP: PICK("OFF", "FWD", "FWD H", "ALT", "ALT H"); break;
    case F_TRIG: PICK("FREE", "MIDI", "NOTES", "SEQ"); break;
    case F_BPM: { char t[8]; itoa_(v / 10, b); cat(b, "."); itoa_(v % 10, t); cat(b, t); } break;
    case F_PCT: itoa_(v, b); cat(b, "%"); break;
    case F_FMA: PICK("-", "BOTH", "MASTER", "SLAVE"); break;
    case F_DW: { char t[8]; if (v == 64) { cat(b, "D=W"); break; } cat(b, v < 64 ? "D" : "W"); itoa_(v < 64 ? 64 - v : v - 64, t); cat(b, t); } break;
    case F_GAIN: PICK("0DB", "+6DB", "+12DB"); break;
    case F_POR: if (P.el[E_KEYMODE]) PICK("FULL", "FINGER"); else PICK("NORMAL", "SUS"); break;
    case F_Q: { char t[8]; itoa_(v / 10, b); cat(b, "."); itoa_(v % 10, t); cat(b, t); } break;
    case F_DIR: PICK("FWD", "REV"); break;
    case F_SPK: PICK("AUTO", "ON", "OFF"); break;
    case F_SW: if (!v) cat(b, "TOUCH"); else itoa_(v, b); break;
    case F_ASG: if (!v) cat(b, "NONE"); else { if (v & 8) cat(b, "1"); if (v & 4) cat(b, "2"); if (v & 1) cat(b, "F"); if (v & 2) cat(b, "A"); } break;
    default: itoa_(v, b);
    }
}
static const prm_t *page_prm(uint32_t k)
{
    const prm_t *q = &PRM[PAGES[SEC_AT[ui.sec] + ui.page[ui.sec]].p + k];
    return q->kind ? q : 0;
}
static void sx_param(const prm_t *q, int32_t v);
static volatile uint8_t spk_quiet;
static void led_show(const prm_t *q);

static void prm_turn(uint32_t k, int32_t e, int fast)
{
    const prm_t *q = page_prm(k);
    int32_t v, n;
    if (!q) return;
    v = prm_get(&P, q);
    if (q->kind == K_BPM) n = clamp(v + e * (fast ? 1 : 10), 200, 3000);
    else if (q->at == PO(beat) && q->kind == K_PAT) n = clamp(v + (e > 0 ? 4 : -4), 8, 16);
    else {
        int32_t span = (int32_t)q->hi - q->lo, st = span > 40 && !(q->fmt == F_FEG || q->fmt == F_MP) ? (fast ? 1 : e > 1 || e < -1 ? 3 : 2) : 1;
        if (span > 200 && !fast) st *= 2;
        n = clamp(v + e * st, q->lo, q->kind == K_EL && q->at == E_WAVE1 && !P.el[E_SYNC] ? 4 : q->hi);
        if ((q->fmt == F_SGN && v != 64 && (v - 64) * (n - 64) < 0)) n = 64;      /* the middle is a stop */
        if ((q->fmt == F_SG2 && v != 128 && (v - 128) * (n - 128) < 0)) n = 128;
        if (q->fmt == F_PAN && v != 64 && (v - 64) * (n - 64) < 0) n = 64;
        if (q->fmt == F_DW && v != 64 && (v - 64) * (n - 64) < 0) n = 64;
    }
    if (n == v) return;
    prm_set(q, n);
    if (q->kind != K_SET) ui.dirty = 1;
    if (q->kind == K_SET) plat_store_save(OBJ_SETTINGS, &set, sizeof set);
    /* recording: the knob takes the next Free EG track armed, or goes on in its own */
    if (eng_feg_rec && EV.playing && q->feg) {
        uint32_t t, f = 9;
        for (t = 0; t < 4u; t++) if ((eng_feg_rec >> t & 1u) && P.feg_prm[t] == q->feg) f = t;
        if (f == 9u) for (t = 0; t < 4u; t++) if ((eng_feg_rec >> t & 1u) && !P.feg_prm[t]) {
            uint32_t i; int32_t s = feg_param_get(&P, q->feg);
            for (i = 0; i < FEG_N; i++) P.feg[t][i] = (uint8_t)s;
            P.feg_on[t] = 1; P.feg_prm[t] = q->feg; break; }
    }
    sx_param(q, n);
    led_show(q);
    ui.rk = (uint8_t)k; ui.rk_t = plat_ms();
    ui.redraw = 1;
}

/* -------------------------------------------------------------------- MIDI --- */
/* SysEx as the AN200's manual lays it out: model 5C the voice, 6D the rhythm tracks, the effect and the parts. Parameter
 * changes, bulk dumps and dump requests, for the pattern being edited. */
#define SXN 2300u
#define FQ 4096u
static uint8_t sx[SXN];                  /* the frame being read: from 43 or 7D to the byte before F7 */
static uint32_t sxn;
static uint8_t fq[FQ];                   /* whole frames, as the interrupt leaves them */
static volatile uint32_t fq_w, fq_r;     /* bytes put and taken, ever */
static uint32_t fq_at;
static uint8_t fq_in;
static uint32_t sx_peer;                 /* the USB session in which something has spoken Yamaha's SysEx to us: it hears the knobs */
int app_sysex(const uint8_t *p, uint32_t n) { return n > 2u && (p[0] == 0x43u || (p[0] == 0x7Du && p[1] == 0x41u && p[2] == 0x50u)); }   /* ours, taken byte by byte below */
void app_sysex_byte(uint8_t b)           /* the USB interrupt */
{
    if (b == 0xF0u) { fq_at = fq_w; fq_in = 1; return; }
    if (!fq_in) return;
    if (fq_in == 1u) { if (b != 0x43u && b != 0x7Du) { fq_in = 0; return; } fq_in = 2; }
    if (fq_at + 1u - fq_r > FQ) { fq_in = 0; return; }   /* no room: the frame is let go, never half taken */
    fq[fq_at++ % FQ] = b;
    if (b == 0xF7u) { fq_in = 0; fq_w = fq_at; }
}
static int sysex_take(void)
{
    uint32_t r = fq_r, n = 0;
    if (r == fq_w) return 0;
    for (;;) { uint8_t b = fq[r++ % FQ]; if (b == 0xF7u) break; if (n < SXN) sx[n++] = b; }
    fq_r = r;
    sxn = n;
    return 1;
}
/* a byte of a block: rd < 0 writes v, else reads. The common block (<1-2>) by its offset */
static uint8_t *common_at(uint32_t o)
{
    if (o < 10u) return (uint8_t *)&P.name[o];
    if (o == 0x0Au) return &P.cat;
    if (o == 0x0Cu) return &P.uni;
    if (o == 0x0Fu) return &P.uni_det;
    if (o == 0x1Bu) return &P.gain;
    if (o == 0x1Du) return &P.drive;
    if (o == 0x1Fu) return &P.amp;
    if (o == 0x21u) return &P.dlpf;
    if (o == 0x23u) return &P.dlevel;
    if (o >= 0x28u && o <= 0x2Eu) return &P.eq[o - 0x28u];
    if (o == 0x5Cu) return &P.feg_trig;
    if (o == 0x5Du) return &P.feg_loop;
    if (o == 0x5Eu) return &P.feg_len;
    if (o >= 0x60u && o < 0x68u) return o & 1u ? &P.feg_on[(o - 0x60u) >> 1] : &P.feg_prm[(o - 0x60u) >> 1];
    return 0;
}
#define C_SIZE (0x68u + 2u * 4u * FEG_N)   /* the voice's common block, its Free EG with it */
#define UV_SIZE (C_SIZE + E_SIZE + Q_SIZE) /* a user pattern's voice: the common block, the element, the steps in one */
static uint32_t block_len(uint32_t model, uint32_t h, uint32_t m)
{
    if (model == 0x5Cu) {
        if (h == 0x20u) return UV_SIZE;
        if (h == 0x10u && m == 0) return C_SIZE;
        if (h == 0x22u || (h == 0x10u && m == 0x0Du)) return 2;
        if (h == 0x10u && m == 0x0Eu) return Q_SIZE;
        if (h == 0x10u && m == 0x10u) return E_SIZE;
        if (h == 0x40u || h == 0x41u || (h == 0x10u && (m == 0x30u || m == 0x31u))) return S_SIZE;
    } else if (model == 0x6Du) {
        if (h == 0) return 0x0A;
        if (h == 2u || h == 0x30u) return 3;
        if (h == 8u || (h >= 0x40u && h <= 0x48u)) return 0x0F;
        if (h == 0x10u || (h >= 0x20u && h <= 0x22u)) return Q_SIZE;
    }
    return 0;
}
static uint8_t block_io(uint32_t model, uint32_t h, uint32_t m, uint32_t o, int wr, uint8_t v)
{
    uint8_t *a = 0;
    if (model == 0x5Cu) {
        if (h == 0x20u && o >= C_SIZE) {
            o -= C_SIZE;
            a = o < E_SIZE ? &P.el[o] : o < E_SIZE + Q_SIZE ? &P.seq[0][o - E_SIZE] : 0;
        } else if (h == 0x20u || (h == 0x10u && m == 0)) {
            if (o == 0x10u || o == 0x11u) {   /* the tempo, tenths and all */
                uint32_t t = P.bpm10 / 10u, d = P.bpm10 % 10u;
                if (!wr) return (uint8_t)(o == 0x10u ? (t >> 7) | d << 3 : t & 127u);
                if (o == 0x10u) { t = (t & 127u) | (v & 3u) << 7; d = v >> 3 & 15u; } else t = (t & 0x180u) | v;
                P.bpm10 = (uint16_t)clamp((int32_t)(t * 10u + d), 1, 3839);
                return 0;
            }
            if (o >= 0x68u) {
                uint32_t k = (o - 0x68u) >> 1, t = k / FEG_N;
                if (t > 3u) return 0;
                a = &P.feg[t][k % FEG_N];
                if (!wr) return (uint8_t)(o & 1u ? *a & 127u : *a >> 7);
                *a = (uint8_t)(o & 1u ? (*a & 128u) | v : (*a & 127u) | (v & 1u) << 7);
                return 0;
            }
            a = common_at(o);
        } else if (h == 0x22u || (h == 0x10u && m == 0x0Du)) a = o == 0 ? &P.scene : o == 1u ? &P.balance : 0;
        else if (h == 0x10u && m == 0x0Eu) a = o < Q_SIZE ? &P.seq[0][o] : 0;
        else if (h == 0x10u && m == 0x10u) a = o < E_SIZE ? &P.el[o] : 0;
        else if (h == 0x40u || h == 0x41u || (h == 0x10u && (m == 0x30u || m == 0x31u))) a = o < S_SIZE ? &P.sc[(h == 0x10u ? m : h) & 1u][o] : 0;
    } else if (model == 0x6Du) {
        if (h == 0) {
            if (o == 7u || o == 8u) {
                if (!wr) return (uint8_t)(o == 7u ? P.gate >> 7 : P.gate & 127u);
                P.gate = (uint16_t)clamp(o == 7u ? (P.gate & 127) | (v & 1) << 7 : (P.gate & 128) | v, 1, 200);
                return 0;
            }
            a = o == 9u ? &P.reverse : 0;
        } else if (h == 2u || h == 0x30u) a = o == 0 ? &P.fx_type : o == 1u ? &P.fx_var : o == 2u ? &P.fx_param : 0;
        else if (h == 8u || (h >= 0x40u && h <= 0x48u)) {
            uint32_t p = h == 8u ? m : h & 15u;
            p = p == 8u ? 0u : p < 3u ? p + 1u : 9u;
            if (p < 4u) a = o >= 5u && o <= 7u ? &P.part[p][o - 5u] : o == 0x0Au ? &P.part[p][M_CUT] : o == 0x0Bu ? &P.part[p][M_RES] : 0;
        } else if (h == 0x10u || (h >= 0x20u && h <= 0x22u)) {
            uint32_t p = h == 0x10u ? m : h & 3u;
            if (p < 3u && o < Q_SIZE) a = &P.seq[p + 1u][o];
        }
    }
    if (!a) return 0;
    if (wr) *a = v;
    return *a;
}
static void pat_sane(pat_t *p);
static uint8_t bulk[SXN];
static void bulk_send(uint32_t model, uint32_t h, uint32_t m)
{
    uint32_t n = block_len(model, h, m), i, k = 0, c = 0;
    if (!n || n + 12u > SXN) return;
    bulk[k++] = 0xF0; bulk[k++] = 0x43; bulk[k++] = 0; bulk[k++] = (uint8_t)model;
    bulk[k++] = (uint8_t)(n >> 7); bulk[k++] = (uint8_t)(n & 127u); bulk[k++] = (uint8_t)h; bulk[k++] = (uint8_t)m; bulk[k++] = 0;
    for (i = 0; i < n; i++) bulk[k++] = block_io(model, h, m, i, 0, 0);
    for (i = 4; i < k; i++) c += bulk[i];
    bulk[k++] = (uint8_t)(-c & 127u); bulk[k++] = 0xF7;
    for (i = 0; i < 400u && plat_sysex_send(bulk, k) != 0; i++) plat_yield();
}
static void dump_all(void)               /* the whole pattern, block by block */
{
    static const uint8_t B[][3] = {{0x5C, 0x10, 0}, {0x5C, 0x10, 0x0D}, {0x5C, 0x10, 0x0E}, {0x5C, 0x10, 0x10}, {0x5C, 0x10, 0x30}, {0x5C, 0x10, 0x31},
                                   {0x6D, 0, 0}, {0x6D, 2, 1}, {0x6D, 8, 0}, {0x6D, 8, 1}, {0x6D, 8, 2}, {0x6D, 8, 8}, {0x6D, 0x10, 0}, {0x6D, 0x10, 1}, {0x6D, 0x10, 2}};
    uint32_t i;
    for (i = 0; i < sizeof B / sizeof B[0]; i++) bulk_send(B[i][0], B[i][1], B[i][2]);
}
static void phone_in(const uint8_t *p, uint32_t n);
static void sysex_do(void)
{
    uint32_t kind, model, i, n = sxn, h, m, l;
    if (n > 3u && sx[0] == 0x7Du) { if (sx[1] == 0x41u && sx[2] == 0x50u) phone_in(sx + 3, n - 3u); return; }
    if (n < 3u) return;
    sx_peer = plat_usb_session();
    kind = sx[1] >> 4; model = sx[2];
    if (n >= 6u && (model == 0x5Cu || model == 0x6Du)) {
        if (kind == 1u) {                /* parameter change */
            uint32_t f = plat_lock();
            h = sx[3]; m = sx[4]; l = sx[5];
            if (model == 0x5Cu && h == 0x10u && m < 0x0Du) { l += m << 7; m = 0; }   /* the voice's common block runs on: its Free EG */
            for (i = 6; i < n; i++) block_io(model, h, m, l + i - 6u, 1, sx[i]);
            plat_unlock(f);
            pat_sane(&P);
            if (model == 0x5Cu && h == 0x10u && m == 0x0Du && l == 0) scene_apply(&P, P.scene);
            ui.dirty = 1;
        } else if (kind == 0u && n >= 9u) {   /* bulk dump */
            uint32_t len = (uint32_t)sx[3] << 7 | sx[4], c = 0;
            for (i = 3; i < n; i++) c += sx[i];
            h = sx[5]; m = sx[6]; l = sx[7];
            if (n == len + 9u && !(c & 127u) && block_len(model, h, m)) {
                for (i = 0; i < len; i++) block_io(model, h, m, l + i, 1, sx[8u + i]);
                pat_sane(&P);
                ui.dirty = 1;
                app_say("SYSEX", "RECEIVED");
            } else app_say("SYSEX", c & 127u ? "BAD SUM" : "IGNORED");
        } else if (kind == 2u) {         /* a dump asked for: 7F 7F 7F, everything */
            if (sx[3] == 0x7Fu) dump_all(); else bulk_send(model, sx[3], sx[4]);
        }
        ui.redraw = 1;
    }
}
static void sx_param(const prm_t *q, int32_t v)   /* a knob turned here, told to the phone */
{
    uint8_t f[12] = {0xF0, 0x43, 0x10, 0x5C, 0x10, 0x10, 0, 0, 0, 0};
    uint32_t n = 7;
    if (q->kind == K_EL || q->kind == K_MTX) { f[6] = (uint8_t)(q->kind == K_EL ? q->at : E_MTX + 3u * ui.mtx + q->at); f[n++] = (uint8_t)v; }
    else if (q->kind == K_EL2) { f[6] = (uint8_t)q->at; put2(f + n, v); n += 2u; }
    else if (q->kind == K_PART) { uint32_t p = q->at >> 3, k = q->at & 7u; f[3] = 0x6D; f[4] = 8; f[5] = (uint8_t)(p ? p - 1u : 8u); f[6] = (uint8_t)(k < 3u ? k + 5u : k + 7u); f[n++] = (uint8_t)v; }
    else if (q->kind == K_FX || (q->kind == K_PAT && q->at == PO(fx_param))) { f[3] = 0x6D; f[4] = 2; f[5] = 1; f[6] = 0; f[n++] = P.fx_type; f[n++] = P.fx_var; f[n++] = P.fx_param; }
    else if (q->kind == K_PAT && q->at == PO(balance)) { f[5] = 0x0D; f[6] = 1; f[n++] = (uint8_t)v; }
    else return;
    f[n++] = 0xF7;
    if (sx_peer && sx_peer == plat_usb_session() && plat_sysex_room() >= n) plat_sysex_send(f, n);   /* never a wait */
}
static void pat_sane(pat_t *p)           /* whatever came in, nothing outside its range */
{
    uint32_t i, t;
    p->magic = PAT_MAGIC;
    if (p->beat != 8u && p->beat != 12u) p->beat = 16;
    p->swing = (uint8_t)clamp(p->swing, 50, 83);
    p->bpm10 = (uint16_t)clamp(p->bpm10, 200, 3000);
    p->gate = (uint16_t)clamp(p->gate, 1, 200);
    p->gain = (uint8_t)clamp(p->gain, 0, 2); p->amp &= 3u; p->reverse &= 1u; p->uni &= 1u;
    p->uni_det = (uint8_t)clamp(p->uni_det, 1, 32);
    p->eq[4] = (uint8_t)clamp(p->eq[4], 10, 120);
    for (i = 0; i < 4u; i++) { if (p->feg_prm[i] > 64u) p->feg_prm[i] = 0; p->feg_on[i] &= 1u; }
    p->fx_type &= 3u; if (p->fx_var > (p->fx_type ? 2u : 3u)) p->fx_var = 0;
    p->el[E_LFO1_WAVE] = (uint8_t)clamp(p->el[E_LFO1_WAVE], 0, 20); p->el[E_LFO2_WAVE] = (uint8_t)clamp(p->el[E_LFO2_WAVE], 0, 20);
    if (p->el[E_SYNC] > 2u) p->el[E_SYNC] = 0;
    if (p->el[E_WAVE1] > (p->el[E_SYNC] ? 6u : 4u)) p->el[E_WAVE1] = 0;
    if (p->el[E_FTYPE] > 5u) p->el[E_FTYPE] = 0;
    if (p->el[E_WAVE2] > 5u) p->el[E_WAVE2] = 0;
    p->el[E_OCT] = (uint8_t)clamp(p->el[E_OCT], 0x3C, 0x44);
    p->el[E_KEYMODE] = (uint8_t)clamp(p->el[E_KEYMODE], 0, 2);
    for (i = 0; i < 15u; i++) if (p->el[E_MTX + 3u * i + 1u] > 46u) p->el[E_MTX + 3u * i + 1u] = 0;
    for (i = 0; i < E_SIZE; i++) p->el[i] &= 127u;
    for (t = 1; t < 4u; t++) for (i = 0; i < 16u; i++) if (p->seq[t][Q_NOTE + i] > 120u) p->seq[t][Q_NOTE + i] = 120;
}

/* ----------------------------------------------------------------- the phone --- */
/* The APM-5 app and the FM-1 as one instrument: F0 7D 41 50 cmd .. F7. The phone holds the same pattern, byte for byte
 * (pat_t); whatever changes it here, a knob, a Scene, a recording, the app sees, and the other way round. PROTOCOL.md */
#define PH_VER 2u
static uint32_t phone;                   /* the USB session the app said hello in */
static uint8_t told[sizeof(pat_t)];      /* what the app has */
static uint32_t ph_sync;                 /* the bytes of a whole pattern sent; all of it: changes only */
static uint8_t ph_ack, ph_acked, ph_saved;
static struct { const prm_t *q; uint32_t t; } led;   /* the LEDs show what is being turned, here or on the phone */
static void led_show(const prm_t *q) { led.q = q; led.t = plat_ms(); }
static int ph_on(void) { return phone && phone == plat_usb_session(); }
static uint32_t ph_head(uint8_t *f, uint8_t cmd) { f[0] = 0xF0; f[1] = 0x7D; f[2] = 0x41; f[3] = 0x50; f[4] = cmd; return 5; }
static int ph_send(uint8_t *f, uint32_t n)   /* never a wait: 0 when there is no room now */
{
    f[n++] = 0xF7;
    return plat_sysex_room() >= n + 8u && plat_sysex_send(f, n) == 0;
}
static uint32_t prm_byte(const prm_t *q)   /* a parameter's place in the pattern, its first byte */
{
    switch (q->kind) {
    case K_EL: case K_EL2: return (uint32_t)PO(el) + q->at;
    case K_PAT: return q->at;
    case K_PART: return (uint32_t)PO(part) + (q->at >> 3) * M_SIZE + (q->at & 7u);
    case K_FX: return PO(fx_type);
    case K_BPM: return PO(bpm10);
    case K_GATE: return PO(gate);
    case K_MTX: return (uint32_t)PO(el) + E_MTX + 3u * ui.mtx + q->at;
    default: return 0x3FFFu;
    }
}
static uint32_t page_now(void) { return SEC_AT[ui.sec] + ui.page[ui.sec]; }
static int ph_same(void)                /* the app has all of it */
{
    uint32_t i;
    if (ph_sync < sizeof P) return 0;
    for (i = 4; i < sizeof P; i++) if (((const uint8_t *)&P)[i] != told[i]) return 0;
    return 1;
}
static void ph_status(uint32_t now)
{
    static uint8_t last[40];
    static uint32_t at;
    uint8_t f[48];
    uint32_t n = ph_head(f, 1), i, d = 0;
    f[n++] = (uint8_t)((EV.playing ? 1u : 0u) | (eng_rec_on ? 2u : 0u) | (ui.dirty ? 4u : 0u) | (EV.clock_ext ? 8u : 0u) | (ph_same() ? 16u : 0u) | (spk_quiet ? 32u : 0u));
    f[n++] = EV.step;
    f[n++] = (uint8_t)(ui.pat >> 7); f[n++] = (uint8_t)(ui.pat & 127);
    f[n++] = (uint8_t)(ui.want >> 7); f[n++] = (uint8_t)(ui.want & 127);
    f[n++] = (uint8_t)(EV.bpm10 >> 7 & 127u); f[n++] = (uint8_t)(EV.bpm10 & 127u);
    f[n++] = cur_trk; f[n++] = ui.seq ? 127u : (uint8_t)page_now(); f[n++] = eng_feg_rec; f[n++] = EV.vmask;
    f[n++] = eng_roll_n; f[n++] = (uint8_t)(EV.bar & 127u); f[n++] = PH_VER; f[n++] = ph_saved; f[n++] = (uint8_t)(ui.oct + 64);
    for (i = 0; i < 4u; i++) {           /* what the four knobs turn now: pattern bytes, 3FFF none */
        const prm_t *q = ui.seq || ui.saving ? 0 : page_prm(i);
        uint32_t o = q ? prm_byte(q) : 0x3FFFu;
        f[n++] = (uint8_t)(o >> 7 & 127u); f[n++] = (uint8_t)(o & 127u);
    }
    {                                    /* a sum of the pattern: hands on both at once can cross on the cable, and the app asks again */
        static uint32_t sum;
        if (f[5] & 16u) for (sum = 7, i = 4; i < sizeof P; i++) sum = sum * 31u + ((const uint8_t *)&P)[i];
        f[n++] = (uint8_t)(sum >> 7 & 127u); f[n++] = (uint8_t)(sum & 127u);
    }
    f[n++] = (uint8_t)(plat_cpu_pct() & 127u);
    for (i = 5; i < n - 1u; i++) if (f[i] != last[i - 5u]) d = 1;
    if (now - at < (d ? 30u : 400u)) return;
    for (i = 5; i < n; i++) last[i - 5u] = f[i];
    if (ph_send(f, n)) at = now;
}
static void ph_run(uint32_t from, uint32_t n)   /* pattern bytes to the app: each its top bit, then the other seven */
{
    uint8_t f[180];
    uint32_t k = ph_head(f, 4), i;
    const uint8_t *b = (const uint8_t *)&P;
    f[k++] = (uint8_t)(from >> 7); f[k++] = (uint8_t)(from & 127u);
    for (i = 0; i < n; i++) { uint8_t v = b[from + i]; f[k++] = v >> 7; f[k++] = v & 127u; told[from + i] = v; }
    if (!ph_send(f, k)) for (i = 0; i < n; i++) told[from + i] = (uint8_t)~b[from + i];   /* next time */
}
static void phone_tick(uint32_t now)
{
    uint32_t i, k, m;
    const uint8_t *b = (const uint8_t *)&P;
    if (!ph_on()) return;
    if (ph_ack != ph_acked) {
        uint8_t f[8];
        k = ph_head(f, 3);
        f[k++] = ph_ack & 127u;
        if (ph_send(f, k)) ph_acked = ph_ack;
    }
    ph_status(now);
    for (m = 0; m < 5u && ph_sync < sizeof P; m++) {
        k = (uint32_t)sizeof P - ph_sync;
        if (k > 80u) k = 80;
        if (plat_sysex_room() < 2u * k + 24u) return;
        ph_run(ph_sync, k);
        ph_sync += k;
    }
    if (ph_sync < sizeof P) return;
    for (i = 4, m = 0; i < sizeof P && m < 6u; i++) if (b[i] != told[i]) {
        k = i;
        while (k + 1u < sizeof P && k + 1u - i < 80u && (b[k + 1u] != told[k + 1u] || (k + 2u < sizeof P && b[k + 2u] != told[k + 2u]))) k++;
        if (plat_sysex_room() < 2u * (k + 1u - i) + 24u) return;
        ph_run(i, k + 1u - i);
        i = k; m++;
    }
}
static const prm_t *prm_at(uint32_t o)   /* the panel's parameter at a pattern byte, for the LEDs */
{
    uint32_t i;
    for (i = 0; i < sizeof PRM / sizeof PRM[0]; i++)
        if (PRM[i].kind && PRM[i].kind != K_SET && PRM[i].kind != K_MTX && prm_byte(&PRM[i]) == o) return &PRM[i];
    return 0;
}
static void track(uint32_t t);
static void phone_in(const uint8_t *p, uint32_t n)
{
    uint32_t v = n > 1u ? p[1] : 0u, v2 = n > 2u ? p[1] << 7 | p[2] : 0u, i, f;
    ph_ack++;
    switch (p[0]) {
    case 0x10: phone = plat_usb_session(); ph_sync = 0; ph_ack = 1; ph_acked = 0; app_say("PHONE", "CONNECTED"); break;
    case 0x11: if (v == 3u) eng_top(); else eng_play(v == 2u ? !EV.playing : v == 1u); break;
    case 0x12: if (n > 2u) pat_ask(clamp((int32_t)v2, 0, (int32_t)NPAT - 1)); break;
    case 0x13:
        if (n > 2u && v2 < NUSER) {
            char t[24];
            int32_t s = (int32_t)(v2 + NFACT);
            pat_name(s, t);
            if (pat_save(v2) == 0) { ui.pat = ui.want = s; ui.dirty = 0; orig = P; ph_saved = (ph_saved + 1u) & 127u; app_say("SAVED", t); }
            else app_say("SAVE", "FAILED");
        }
        break;
    case 0x14: eng_roll_n = (uint8_t)(v == 1u || v == 2u || v == 4u ? v : 0u); break;
    case 0x15: eng_rec_on = v & 1u; eng_rec_track = cur_trk; ui.dirty = 1; break;
    case 0x16: eng_feg_rec = v & 15u; ui.dirty = 1; break;
    case 0x17:                           /* pattern bytes, written as they are */
        if (n < 5u) break;
        f = plat_lock();
        for (i = 0; 3u + 2u * i + 1u < n; i++) {
            uint32_t o = v2 + i;
            if (o < 4u || o >= sizeof P) continue;
            ((uint8_t *)&P)[o] = told[o] = (uint8_t)((p[3u + 2u * i] & 1u) << 7 | (p[4u + 2u * i] & 127u));
        }
        plat_unlock(f);
        pat_sane(&P);
        ui.dirty = 1;
        if (n <= 8u && (led.q = prm_at(v2)) != 0) led.t = plat_ms();
        if (n <= 6u && v2 >= PO(seq) && v2 < PO(feg)) ui.step = (uint8_t)(((v2 - PO(seq)) % Q_SIZE - 6u) & 15u);
        break;
    case 0x18:                           /* the patterns' names, up to eight at a time */
        if (n > 3u) {
            uint8_t o[112];
            uint32_t k = ph_head(o, 2), c = p[3] > 8u ? 8u : p[3], j;
            static pat_t t;
            if (v2 + c > NPAT) c = NPAT > v2 ? NPAT - v2 : 0;
            o[k++] = (uint8_t)(v2 >> 7); o[k++] = (uint8_t)(v2 & 127u); o[k++] = (uint8_t)c;
            for (i = 0; i < c; i++) {
                int ok = v2 + i < NFACT || user_ok(v2 + i - NFACT);
                if (ok) pat_read((int32_t)(v2 + i), &t);
                o[k++] = (uint8_t)ok;
                for (j = 0; j < 10u; j++) o[k++] = ok && t.name[j] >= 32 && t.name[j] < 127 ? (uint8_t)t.name[j] : 32u;
            }
            o[k++] = 0xF7;
            plat_sysex_send(o, k);
        }
        break;
    case 0x19:                           /* the FM-1's four knobs follow what is touched on the phone: the page with that byte */
        if (n > 2u && v2 < sizeof P) {
            uint32_t pg = page_now(), c, k;
            for (c = 0; c < SEC_AT[NSEC]; c++, pg = (pg + 1u) % SEC_AT[NSEC]) {   /* the page it is on first */
                const prm_t *q = &PRM[PAGES[pg].p];
                for (k = 0; k < 4u; k++) if (q[k].kind && q[k].kind != K_SET && (prm_byte(&q[k]) == v2 || (q[k].kind == K_MTX && v2 >= PO(el) + E_MTX && v2 < PO(el) + E_MTX + 45u))) break;
                if (k == 4u) continue;
                if (q[0].kind == K_MTX) ui.mtx = (uint8_t)((v2 - PO(el) - E_MTX) / 3u);
                for (i = 0; i < NSEC; i++) if (pg >= SEC_AT[i] && pg < SEC_AT[i + 1u]) { ui.sec = (uint8_t)i; ui.page[i] = (uint8_t)(pg - SEC_AT[i]); }
                break;                   /* (while it shows its steps they stay: the page is there when it goes back) */
            }
        }
        break;
    case 0x1A: if (v < 4u && v != cur_trk) track(v); break;
    case 0x1B:                           /* the app has worked out the same: nothing of it goes back */
        {
            static pat_t was;
            was = P;
            f = plat_lock(); scene_apply(&P, v); plat_unlock(f);
            for (i = 4; i < PO(feg); i++) if (((const uint8_t *)&was)[i] != ((const uint8_t *)&P)[i]) told[i] = ((const uint8_t *)&P)[i];
        }
        break;
    case 0x1C: scene_store(&P, v & 1u); P.scene = v & 1u ? 127 : 0; ui.dirty = 1; app_say("SCENE STORED", v & 1u ? "2" : "1"); break;
    case 0x1D: pat_ask(ui.pat); break;
    case 0x1E: ph_sync = 0; break;
    default: break;
    }
    ui.redraw = 1;
}

/* controllers, as the manual lists them for the synth and the rhythm tracks */
static void cc_in(uint32_t t, uint32_t c, uint32_t v)
{
    static const uint8_t C[][2] = {{5, E_PORTA}, {71, E_RESO}, {72, E_AR}, {73, E_AA}, {74, E_CUTOFF}, {75, E_AD}};
    uint32_t i;
    if (t == 0) {
        for (i = 0; i < 6u; i++) if (C[i][0] == c) { P.el[C[i][1]] = (uint8_t)(c == 71u && v < 13u ? 13u : v); return; }
        if (c == 120u || c == 123u) { for (i = 0; i < 128u; i++) (void)i; eng_ctrl(64, 0); return; }
        if (c < 96u && c != 7u && c != 10u) eng_ctrl(c, v);
    } else if (c == 71u) P.part[t][M_RES] = (uint8_t)v;
    else if (c == 74u) P.part[t][M_CUT] = (uint8_t)v;
    if (c == 7u) P.part[t][M_VOL] = (uint8_t)v;
    if (c == 10u) P.part[t][M_PAN] = (uint8_t)v;
    if (c == 94u) P.part[t][M_SEND] = (uint8_t)v;
}
static volatile int32_t pc_ask = -1;     /* a program change: a pattern asked for, loaded by the main loop */
#ifdef PLAT_HOST                         /* the simulator runs faster than the clock on the wall: its own time */
static uint32_t host_t24;
#define MIDI_T24 host_t24
#else
#define MIDI_T24 plat_midi_in_t24()
#endif
static void midi_in(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = pkt >> 8 & 0xFFu, d1 = pkt >> 16 & 127u, d2 = pkt >> 24 & 127u, ch = st & 15u;
        if (st >= 0xF8u) { eng_clock(st, MIDI_T24); continue; }
        if (ch > 3u) continue;
        switch (st & 0xF0u) {
        case 0x90: eng_note(ch, d1, d2); break;
        case 0x80: eng_note(ch, d1, 0); break;
        case 0xB0: cc_in(ch, d1, d2); break;
        case 0xC0: if (ch == 0) pc_ask = (int32_t)d1; break;
        case 0xD0: if (ch == 0) eng_ctrl(96, d1); break;
        case 0xE0: if (ch == 0) eng_bend((int32_t)(d2 << 7 | d1) - 8192); break;
        default: break;
        }
    }
}

static int32_t cap[2u * APP_BLOCK];
const int32_t *app_usb_capture(const int32_t *lr, uint32_t n) { (void)lr; (void)n; return cap; }
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static uint8_t was;
#ifdef PLAT_HOST
    host_t24 += n * 24000u / 441u * 10u;
#endif
    midi_in();
    if (EV.playing != was) {             /* told to whoever follows us */
        was = EV.playing;
        if (set.sync_out && !EV.clock_ext) plat_midi_send(0x0Fu | (was ? 0xFAu : 0xFCu) << 8, TO_USB);
    }
    eng_render(lr, n, master_q12);
    {                                    /* the cable gets the sound even while the speaker rests */
        uint32_t i;
        for (i = 0; i < 2u * n; i++) { cap[i] = lr[i]; if (spk_quiet) lr[i] = 0; }
    }
    while (eng_clock_out) {
        eng_clock_out--;
        if (set.sync_out && !EV.clock_ext) plat_midi_send(0x0Fu | 0xF8u << 8, TO_USB);
    }
}
void app_panic(void) { eng_panic(); }

/* ------------------------------------------------------------------- input --- */
static int cpu2_go(void (*fn)(uint32_t), uint32_t a) { return plat_cpu2_run(fn, a); }
static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;
static const char *const TRK[4] = {"SYNTH", "RHYTHM 1", "RHYTHM 2", "RHYTHM 3"};
static void inst_name(uint32_t n, char *b)
{
    static const struct { uint8_t at; const char *nm; } G[] = {{0, "PULSE BS"}, {12, "SINE BS"}, {24, "PICK BS"}, {36, "BD"}, {51, "SD"}, {65, "RIM"},
        {67, "HH C1"}, {68, "HH O1"}, {69, "HH C2"}, {70, "HH O2"}, {71, "HH C3"}, {72, "HH O3"}, {73, "HH C4"}, {74, "HH O4"}, {75, "TOM"}, {80, "CRASH"}, {81, "RIDE"},
        {82, "BELL"}, {83, "TAMB"}, {84, "TABLA"}, {87, "UDU"}, {90, "CLAVE"}, {91, "MARACAS"}, {92, "SHAKER"}, {93, "CLAP"}, {94, "SCRATCH"}, {98, "RIPPER"},
        {99, "ZAP"}, {101, "REV LOW"}, {102, "VIBRA"}, {103, "METAL"}, {104, "CLICK"}, {105, "GT ATK"}, {106, "GT PWR"}, {107, "STAB"}, {108, "SLOW BS"},
        {109, "FING BS"}, {110, "SYN BS"}, {114, "DIGI"}, {121, 0}};
    uint32_t i;
    char t[6];
    for (i = 0; G[i + 1u].nm && G[i + 1u].at <= n; i++) {}
    b[0] = 0;
    cat(b, G[i].nm);
    if ((uint32_t)(G[i + 1u].at - G[i].at) > 1u) { cat(b, " "); itoa_((int32_t)(n - G[i].at) + 1, t); cat(b, t); }
}
static void note_name(int32_t n, char *b)   /* Yamaha's octaves: 60 is C3 */
{
    static const char *const N[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    char o[6];
    b[0] = 0; cat(b, N[n % 12]); itoa_(n / 12 - 2, o); cat(b, o);
}
static void step_turn(uint32_t k, int32_t e)   /* the step's note (or sound), velocity, length, pitch */
{
    uint8_t *q = P.seq[cur_trk];
    uint32_t i = ui.step;
    int32_t v;
    if (k == 0) q[Q_NOTE + i] = (uint8_t)clamp(q[Q_NOTE + i] + e, 0, cur_trk ? 120 : 127);
    else if (k == 1u) q[Q_VEL + i] = (uint8_t)clamp(q[Q_VEL + i] + e * 3, 1, 127);
    else if (k == 2u) {
        v = (q[Q_GATEH + i] << 7 | q[Q_GATEL + i]) + e * ((q[Q_GATEH + i] << 7 | q[Q_GATEL + i]) > 128 ? 16 : 4);
        v = clamp(v, 0, 1023);
        q[Q_GATEL + i] = (uint8_t)(v & 127); q[Q_GATEH + i] = (uint8_t)(v >> 7);
    } else if (cur_trk) {
        v = q[Q_PITCH + i] > 63 ? q[Q_PITCH + i] - 128 : q[Q_PITCH + i];
        q[Q_PITCH + i] = (uint8_t)(clamp(v + e, -64, 24) & 127);
    }
    q[Q_MUTE + i] = 0;
    ui.kedit = 1; ui.dirty = 1; ui.redraw = 1; ui.rk = (uint8_t)k; ui.rk_t = plat_ms();
}
static void section(uint32_t s)
{
    if (ui.saving) { ui.saving = 0; ui.redraw = 1; return; }
    if (ui.sec == s && !ui.seq) ui.page[s] = (uint8_t)((ui.page[s] + 1u) % (uint32_t)(SEC_AT[s + 1u] - SEC_AT[s]));
    ui.sec = (uint8_t)s;
    if (ui.seq) ui.seq = 0;
    ui.redraw = 1;
}
static void press(uint32_t k, int shift)
{
    char t[24];
    if (shift) ui.shift_used = 1;
    switch (k) {
    case B_HOME: section(S_HOME); break;
    case B_FX: section(S_FX); break;
    case B_ENV: section(S_ENV); break;
    case B_LFO: section(S_LFO); break;
    case B_EDIT: section(S_EDIT); break;
    case B_GLO: section(S_GLO); break;
    case B_ARP: section(S_FREE); break;
    case B_SEQ: ui.seq ^= 1u; ui.saving = 0; app_say(ui.seq ? "STEPS" : "KEYS", TRK[cur_trk]); break;
    case B_PLAY: if (shift) eng_top(); else eng_play(!EV.playing); break;
    case B_REC:
        if (shift || ui.sec == S_FREE) { /* the Free EG: every track not in use takes a knob */
            uint32_t i, m = 0;
            if (eng_feg_rec) { eng_feg_rec = 0; app_say("FREE EG", "RECORDED"); break; }
            for (i = 0; i < 4u; i++) if (!P.feg_prm[i]) m |= 1u << i;
            if (!m) { app_say("FREE EG", "ALL IN USE"); break; }
            eng_feg_rec = (uint8_t)m;
            app_say("FREE EG", "TURN A KNOB");
        } else { eng_rec_on ^= 1u; eng_rec_track = cur_trk; app_say(eng_rec_on ? "REC" : "REC OFF", eng_rec_on ? TRK[cur_trk] : ""); }
        ui.dirty = 1;
        break;
    case B_OCTDN: case B_OCTUP:
        if (plat_buttons() >> B_SAVE & 1u) {   /* SAVE held: the sound into Scene 1 or 2 */
            scene_store(&P, k == B_OCTUP);
            P.scene = k == B_OCTUP ? 127 : 0;
            ui.saving = 0; ui.shift_used = 2; ui.dirty = 1;
            app_say("SCENE STORED", k == B_OCTUP ? "2" : "1");
        } else if (shift) { scene_apply(&P, k == B_OCTUP ? 127 : 0); app_say("SCENE", k == B_OCTUP ? "2" : "1"); }
        else {
            ui.oct = (int8_t)clamp(ui.oct + (k == B_OCTUP ? 1 : -1), -4, 4);
            sgn(ui.oct, t); app_say("OCTAVE", t);
        }
        break;
    default: break;
    }
}
static void save_release(void)           /* SAVE: the first press asks where, the second saves */
{
    char t[24];
    if (!ui.saving) {
        ui.saving = 1;
        ui.name_at = 0;
        if (ui.pat >= (int32_t)NFACT) ui.slot = ui.pat - (int32_t)NFACT;
        else { ui.slot = 0; while (ui.slot < (int32_t)NUSER - 1 && user_ok((uint32_t)ui.slot)) ui.slot++; }
    } else {
        int32_t n = ui.slot + (int32_t)NFACT;
        ui.saving = 0;
        pat_name(n, t);
        if (pat_save((uint32_t)ui.slot) == 0) { ui.pat = ui.want = n; ui.dirty = 0; orig = P; app_say("SAVED", t); }
        else app_say("SAVE", "FAILED");
    }
    ui.redraw = 1;
}
static void key_play(uint32_t k, int down)
{
    uint32_t v;
    char t[16];
    if (down) {
        int32_t n = cur_trk ? 36 + (int32_t)k + 12 * ui.oct : 53 + (int32_t)k + 12 * ui.oct;
        if (n < 0 || n > (cur_trk ? 120 : 127)) return;
        v = set.vel ? set.vel : touch_vel(k);
        if (!v) v = 1;
        ui.knote[k] = (uint8_t)n; ui.kon[k] = (uint8_t)(cur_trk + 1u);
        eng_note(cur_trk, (uint32_t)n, v);
        plat_midi_send(0x09u | (0x90u | cur_trk) << 8 | (uint32_t)n << 16 | v << 24, TO_USB);
        if (cur_trk) { inst_name((uint32_t)n, t); app_say(TRK[cur_trk], t); }
    } else if (ui.kon[k]) {
        eng_note(ui.kon[k] - 1u, ui.knote[k], 0);
        plat_midi_send(0x08u | (0x80u | (ui.kon[k] - 1u)) << 8 | (uint32_t)ui.knote[k] << 16, TO_USB);
        ui.kon[k] = 0;
    }
}
static void track(uint32_t t) { cur_trk = (uint8_t)t; eng_rec_track = (uint8_t)t; app_say("TRACK", TRK[t]); }
static void seq_key(uint32_t k, int down)
{
    uint32_t i;
    for (i = 0; i < 16u; i++) if (WK[i] == k) {   /* a white key: a step; tapped, on or off; held, the knobs are its */
        if (down) { ui.step = (uint8_t)i; ui.kstep = (uint8_t)(i + 1u); ui.kedit = 0; }
        else if (ui.kstep == i + 1u) { if (!ui.kedit) { P.seq[cur_trk][Q_MUTE + i] ^= 1u; ui.dirty = 1; } ui.kstep = 0; }
        ui.redraw = 1;
        return;
    }
    for (i = 0; i < 11u; i++) if (BK[i] == k) {
        if (i >= 8u) eng_roll_n = down ? (uint8_t)(1u << (i - 8u)) : 0;   /* the last three: a roll of 1, 2, 4 steps */
        else if (!down) return;
        else if (i < 4u) track(i);
        else { P.mute ^= (uint8_t)(1u << (i - 4u)); app_say(P.mute >> (i - 4u) & 1u ? "MUTED" : "ON", TRK[i - 4u]); ui.dirty = 1; }
        ui.redraw = 1;
    }
}
static void lights(uint32_t btn)
{
    uint32_t b = btn & ~(1u << B_PLAY), k = 0, dk = 0, i, on = 0;
    static const uint8_t SB[NSEC] = {B_HOME, B_FX, B_ENV, B_LFO, B_EDIT, B_GLO, B_ARP};
    if (ui.seq) {
        for (i = 0; i < 16u; i++) {
            uint32_t bit = 1u << WK[i];
            int s = !P.seq[cur_trk][Q_MUTE + i] && i < P.beat;
            if (EV.playing && EV.step == i) s = !s;
            if (s) k |= bit; else if (i < P.beat) dk |= bit;
        }
        k |= 1u << BK[cur_trk];
        for (i = 0; i < 4u; i++) if (!(P.mute >> i & 1u)) dk |= 1u << BK[4u + i];
        if (eng_roll_n) k |= 1u << BK[eng_roll_n == 4u ? 10 : eng_roll_n == 2u ? 9 : 8];
        b |= 1u << B_SEQ;
    } else { for (i = 0; i < NKEYS; i++) if (ui.kon[i]) k |= 1u << i; b |= 1u << SB[ui.sec]; }
    if (ui.dirty || ui.saving) b |= 1u << B_SAVE;
    if (eng_rec_on || eng_feg_rec) b |= 1u << B_REC;
    if (EV.playing) on = (EV.step & 3u) == 0 ? LED_PLAY_GREEN : 0;
    plat_lights(b | on, k, 0x3FFFu & ~b, dk, 1);
}
static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, sh = btn >> B_SEL & 1u, ch;
    int32_t e;
    touch_poll();
    keys = touch_keys();
    ch = keys ^ ui.keys;
    for (k = 0; k < NKEYS; k++) if (ch >> k & 1u) {
        int down = (int)(keys >> k & 1u);
        if (!down && ui.kon[k]) key_play(k, 0);
        else if (ui.seq) seq_key(k, down);
        else if (down) key_play(k, 1);
    }
    ui.keys = keys;
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if ((btn & bit) && !(ui.btn & bit)) { if (k == B_SAVE) ui.shift_used = 0; else if (k != B_SEL) press(k, (int)sh); }
        if (!(btn & bit) && (ui.btn & bit) && k == B_SAVE) { if (ui.shift_used != 2u) save_release(); ui.shift_used = 0; }
    }
    if (btn != ui.btn) ui.redraw = 1;
    ui.btn = btn;
    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (ui.saving) ui.slot = clamp(ui.slot + e, 0, NUSER - 1);
        else pat_ask(clamp(ui.want + e * (sh ? 16 : 1), 0, (int32_t)NPAT - 1));
        ui.redraw = 1;
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {  /* the Scene knob */
        int32_t x = clamp(P.scene + e * (sh ? 1 : 5), 0, 127);
        if (x != P.scene) { uint32_t f = plat_lock(); scene_apply(&P, (uint32_t)x); plat_unlock(f); }
        ui.redraw = 1;
    }
    if ((e = plat_enc(EN_SELECT)) != 0) {
        if (ui.seq) track((uint32_t)((cur_trk + 4 + (e > 0 ? 1 : -1)) & 3));
        else if (PAGES[SEC_AT[ui.sec] + ui.page[ui.sec]].p == 108u && ui.mtx + e >= 0 && ui.mtx + e < 15) ui.mtx = (uint8_t)(ui.mtx + e);
        else {
            int32_t n = SEC_AT[ui.sec + 1u] - SEC_AT[ui.sec], pg = clamp(ui.page[ui.sec] + (e > 0 ? 1 : -1), 0, n - 1);
            ui.page[ui.sec] = (uint8_t)pg;
        }
        ui.redraw = 1;
    }
    for (k = 0; k < 4u; k++) if ((e = plat_enc((int)(EN_K1 + k))) != 0) {
        if (ui.saving) {                 /* the name: where, and which letter */
            if (k == 0) ui.name_at = (uint8_t)clamp(ui.name_at + e, 0, 9);
            if (k == 1u) { int32_t c = clamp(P.name[ui.name_at], 32, 90) + e; P.name[ui.name_at] = (char)clamp(c, 32, 90); }
            ui.redraw = 1;
        } else if (ui.seq) step_turn(k, e);
        else prm_turn(k, e, (int)sh);
    }
    lights(btn);
}
void app_input_only(void) { input(); }

/* ------------------------------------------------------------------ screen --- */
/* navy panel, orange sections, silver body, black knobs and red LEDs */
#define COL_BG RGB(24, 54, 78)
#define COL_PAN RGB(14, 36, 54)
#define COL_LN RGB(58, 92, 118)
#define COL_OR RGB(232, 162, 56)
#define COL_SIL RGB(206, 212, 224)
#define COL_SH RGB(160, 170, 186)
#define COL_INK RGB(16, 22, 30)
#define COL_GRY RGB(92, 104, 120)
#define COL_TX RGB(178, 200, 218)
#define COL_HI RGB(250, 252, 255)
#define COL_REC RGB(255, 40, 44)
#define COL_OFF RGB(58, 12, 14)
#define COL_BLK RGB(10, 10, 12)
static const uint16_t TC[4] = {COL_OR, COL_HI, COL_REC, RGB(120, 190, 235)};   /* the Free EG's four curves */

static void txt_c(int32_t x, int32_t y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x - text_w(f, s) / 2, y, f, s, c); }
static void cv_mix(int32_t x, int32_t y, uint16_t c, float a)   /* c over what is there, a 0..1 */
{
    uint32_t p, k = (uint32_t)(fm_clampf(a, 0.0f, 1.0f) * 32.0f), r, g, b;
    if ((uint32_t)x >= cv_w || (uint32_t)y >= cv_h || !k) return;
    p = swap16(cv_px[(uint32_t)y * cv_w + (uint32_t)x]);
    r = ((p >> 11) * (32u - k) + (uint32_t)(c >> 11) * k) >> 5;
    g = ((p >> 5 & 63u) * (32u - k) + (uint32_t)(c >> 5 & 63u) * k) >> 5;
    b = ((p & 31u) * (32u - k) + (uint32_t)(c & 31u) * k) >> 5;
    cv_px[(uint32_t)y * cv_w + (uint32_t)x] = swap16(r << 11 | g << 5 | b);
}
/* a black knob with a white pointer in its orange scale: v and the pattern's own setting o (or below 0) in 0..1, lit from
 * the middle when mid */
static void knob(int32_t cx, int32_t cy, float v, float o, int mid, int touched)
{
    int32_t x, y;
    float an = (v * 270.0f - 135.0f) * (1.0f / 360.0f), sx_ = fm_sin_turns(an), cx_ = fm_sin_turns(an + 0.25f), ov = o * 0.75f + 0.125f;
    float lo = mid ? fm_minf(v, 0.5f) : 0.0f, hi = mid ? fm_maxf(v, 0.5f) : v;
    lo = lo * 0.75f + 0.125f; hi = hi * 0.75f + 0.125f;
    if (mid && hi - lo < 0.012f) { lo = 0.494f; hi = 0.506f; }
    for (y = -21; y <= 21; y++) for (x = -21; x <= 21; x++) {
        float r2 = (float)(x * x + y * y), r, t;
        if (r2 > 460.0f) continue;
        r = fm_sqrtf(r2);
        if (r > 14.6f) {                 /* the scale: turns from straight down, clockwise */
            float ax = fm_fabsf((float)x), ay = fm_fabsf((float)y), q = fm_minf(ax, ay) / fm_maxf(ax, ay), a = q * (0.1590f - 0.0308f * q * q + 0.0068f * q * q * q), w;
            if (ax > ay) a = 0.25f - a;  /* from the vertical, 0..0.25 */
            a = y > 0 ? (x <= 0 ? a : 1.0f - a) : (x <= 0 ? 0.5f - a : 0.5f + a);
            if (a < 0.122f || a > 0.878f) continue;
            w = fm_clampf(r - 14.9f, 0.0f, 1.0f) * fm_clampf(20.3f - r, 0.0f, 1.0f);
            cv_mix(cx + x, cy + y, a >= lo && a <= hi ? COL_OR : COL_SH, w);
            if (o >= 0.0f && fm_fabsf(a - ov) < 0.011f && r > 15.5f) cv_mix(cx + x, cy + y, COL_INK, 1.0f);
        } else {
            cv_mix(cx + x, cy + y, RGB(120, 130, 140), fm_clampf(14.2f - r, 0.0f, 1.0f));
            cv_mix(cx + x, cy + y, y < -5 ? RGB(62, 68, 72) : y > 6 ? RGB(24, 26, 28) : RGB(40, 44, 48), fm_clampf(13.0f - r, 0.0f, 1.0f));
            t = (float)x * sx_ - (float)y * cx_;          /* along the pointer, and across */
            if (t > 3.0f && t < 12.6f) cv_mix(cx + x, cy + y, touched ? COL_REC : COL_HI, fm_clampf(2.1f - fm_fabsf((float)x * cx_ + (float)y * sx_), 0.0f, 1.0f));
        }
    }
}
/* the LED window: seven segments a digit, the ones that are off just visible */
static void led_digit(int32_t x, int32_t y, uint32_t s, int dot)
{
    static const uint8_t R[7][4] = {{2, 0, 9, 3}, {10, 2, 3, 9}, {10, 13, 3, 9}, {2, 21, 9, 3}, {0, 13, 3, 9}, {0, 2, 3, 9}, {2, 11, 9, 2}};
    uint32_t i;
    for (i = 0; i < 7u; i++) {
        int32_t sl = R[i][1] < 11 ? 1 : 0;   /* a slight slant */
        cv_rect(x + R[i][0] + sl, y + R[i][1], R[i][2], R[i][3], s >> i & 1u ? COL_REC : COL_OFF);
    }
    if (dot) cv_rect(x + 14, y + 21, 3, 3, COL_REC);
}
static uint32_t seg(char c)
{
    static const uint8_t D[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    if (c >= '0' && c <= '9') return D[c - '0'];
    return c == '-' ? 0x40u : c == 'P' ? 0x73u : c == 'U' ? 0x3Eu : c == 'L' ? 0x38u : c == 'R' ? 0x50u : c == 'S' ? 0x6Du : c == 'E' ? 0x79u : c == 'D' ? 0x5Eu : c == 'O' ? 0x5Cu : c == 'N' ? 0x54u : c == 'F' ? 0x71u : 0u;
}
static void led_text(int32_t x, int32_t y, const char *t)   /* four places, to the right; a dot goes with the digit before it */
{
    char c[4] = {' ', ' ', ' ', ' '};
    uint8_t d[4] = {0, 0, 0, 0};
    int32_t i, k = 3, n = 0, dot = 0;
    while (t[n]) n++;
    for (i = n - 1; i >= 0 && k >= 0; i--) { if (t[i] == '.') { dot = 1; continue; } c[k] = t[i]; d[k] = (uint8_t)dot; dot = 0; k--; }
    cv_rect(x, y, 80, 34, COL_BLK);
    for (i = 0; i < 4; i++) led_digit(x + 6 + i * 18, y + 5, seg(c[i]), d[i]);
}
static int led_on(void) { return led.q && plat_ms() - led.t < 1500u; }
static void draw_head(void)
{
    char t[24], b[24];
    uint32_t i;
    int32_t x;
    cv_rect(3, 3, 82, 36, RGB(120, 128, 138));
    if (ui.saving) pat_name(ui.slot + (int32_t)NFACT, t);
    else if (led_on()) {                 /* a parameter's value */
        int32_t v = prm_get(&P, led.q);
        prm_text(led.q, v, t);
        for (i = 0; t[i]; i++) if (!((t[i] >= '0' && t[i] <= '9') || t[i] == '-' || t[i] == '+' || t[i] == '.' || t[i] == '%')) break;
        if (t[i]) itoa_(v - led.q->lo, t);
        else { for (i = 0; t[i]; i++) if (t[i] == '+' || t[i] == '%') t[i] = ' '; if (i && t[i - 1u] == ' ') t[i - 1u] = 0; }
    } else pat_name(ui.want, t);
    led_text(4, 4, t);
    if (ui.msg_until && plat_ms() < ui.msg_until) {
        cv_text(94, 3, &FONT_XS, ui.msg[0], COL_OR);
        cv_text(94, 18, &FONT_B, ui.msg[1], COL_HI);
        return;
    }
    if (led_on() && !ui.saving) {
        prm_text(led.q, prm_get(&P, led.q), t);
        cv_text(94, 3, &FONT_XS, led.q->nm, COL_OR);
        cv_text(94, 18, &FONT_B, t, COL_HI);
        return;
    }
    for (i = 0; i < 10u; i++) t[i] = P.name[i] < 32 ? ' ' : P.name[i];
    for (i = 10; i && t[i - 1u] == ' '; i--) {}
    t[i] = 0;
    if (ui.dirty) cat(t, "*");
    cv_text(94, 3, &FONT_B, t, ui.want != ui.pat ? COL_TX : COL_HI);
    b[0] = 0; itoa_((int32_t)(EV.bpm10 + 5u) / 10, b);
    x = cv_text(94, 22, &FONT_XS, "BPM ", COL_OR);
    x = cv_text(x, 22, &FONT_XS, b, EV.clock_ext ? COL_REC : COL_HI);
    if (ph_on()) x = cv_text(x + 8, 22, &FONT_XS, "PHONE", COL_TX);
    if (spk_quiet) cv_text(x + 8, 22, &FONT_XS, "USB", COL_TX);
    for (i = 0; i < 2u; i++) {           /* PLAY and REC, as LEDs */
        uint32_t on = i ? (uint32_t)(eng_rec_on || eng_feg_rec) : (uint32_t)(EV.playing && (EV.step & 3u) < 2u);
        cv_rect(228, 6 + (int32_t)i * 12, 7, 5, on ? COL_REC : COL_OFF);
    }
}
static void curve(const float *v, int32_t n, int32_t x0, int32_t w, int32_t y0, int32_t h, uint16_t c)   /* v 0..1, a line two pixels thick */
{
    int32_t i, px = 0, py = 0;
    for (i = 0; i < n; i++) {
        int32_t x = x0 + i * w / (n - 1), y = y0 + h - 1 - (int32_t)(fm_clampf(v[i], 0.0f, 1.0f) * (float)(h - 1));
        if (i) { cv_line(px, py, x, y, c); cv_line(px, py + 1, x, y + 1, c); }
        px = x; py = y;
    }
}
static void draw_eg(uint32_t a, int32_t y0, int32_t h, uint16_t c)
{
    float v[5], x[5], s = (float)P.el[a + 2u] / 127.0f;
    int32_t i;
    x[0] = 8; x[1] = 8 + (float)P.el[a] * 0.44f; x[2] = x[1] + 4 + (float)P.el[a + 1u] * 0.5f; x[3] = 168; x[4] = 170 + (float)P.el[a + 3u] * 0.48f;
    v[0] = 0; v[1] = 1; v[2] = s; v[3] = s; v[4] = 0;
    for (i = 0; i < 4; i++) {
        int32_t k, n = i == 2 ? 1 : 10, px = (int32_t)x[i], py = y0 + h - 1 - (int32_t)(v[i] * (float)(h - 1));
        for (k = 1; k <= n; k++) {       /* the bends of a real envelope */
            float u = (float)k / (float)n, f = i == 0 ? 1.27f * (1.0f - fm_expf(-1.55f * u)) : i == 2 ? 1.0f : 1.018f * (1.0f - fm_expf(-4.0f * u));
            int32_t nx = (int32_t)(x[i] + (x[i + 1] - x[i]) * u), ny = y0 + h - 1 - (int32_t)(fm_clampf(v[i] + (v[i + 1] - v[i]) * f, 0, 1) * (float)(h - 1));
            cv_line(px, py, nx, ny, c); cv_line(px, py + 1, nx, ny + 1, c);
            px = nx; py = ny;
        }
    }
}
static void draw_vcf(int32_t y0, int32_t h)
{
    float v[57], k = fm_exp2f(-((float)P.el[E_RESO] - 25.0f) * (6.6f / 102.0f)) * 1.414f;
    uint32_t i, t = P.el[E_FTYPE];
    k = fm_maxf(k, 0.06f);
    for (i = 0; i < 57u; i++) {
        float w = fm_exp2f((float)i * (10.0f / 56.0f) - (float)P.el[E_CUTOFF] * (10.0f / 127.0f)), w2 = w * w, d = (1.0f - w2) * (1.0f - w2) + k * k * w2, m;
        m = t == 3u ? k * k * w2 / d : t == 4u ? w2 * w2 / d : t == 5u ? (1.0f - w2) * (1.0f - w2) / d : 1.0f / d;
        if (t == 0u) m /= 1.0f + w2 * w2;
        if (t == 1u) m /= 1.0f + w2;
        v[i] = 0.6f + 0.05017f * fm_log2f(m + 1e-7f);   /* -36 .. +24 dB */
    }
    curve(v, 57, 4, 232, y0, h, TC[0]);
}
static void draw_graph(uint32_t g, int32_t y0, int32_t h)
{
    float v[64];
    uint32_t i;
    cv_rect(0, y0 - 2, 240, h + 4, COL_PAN);
    cv_rect(0, y0 + h / 2, 240, 1, COL_LN);
    if (g == G_SCOPE) {                  /* from a rising crossing, so it stands still */
        uint32_t s = 0;
        for (i = 1; i < 60u; i++) if (eng_scope[i - 1u] < 0 && eng_scope[i] >= 0) { s = i; break; }
        for (i = 0; i < 64u; i++) v[i] = 0.5f + (float)eng_scope[(s + i) & 127u] * (1.1f / 32768.0f);
        curve(v, 64, 4, 232, y0, h, TC[0]);
    } else if (g == G_AEG) draw_eg(E_AA, y0, h, TC[0]);
    else if (g == G_FEG) draw_eg(E_FA, y0, h, TC[0]);
    else if (g == G_VCF) draw_vcf(y0, h);
    else if (g == G_LFO) {
        uint32_t w = P.el[ui.page[S_LFO] == 2u ? E_LFO2_WAVE : E_LFO1_WAVE];
        for (i = 0; i < 64u; i++) v[i] = 0.5f + 0.45f * eng_lfo_shape(w, (float)i / 64.0f);
        curve(v, 64, 4, 232, y0, h, TC[0]);
    } else if (g == G_FREE) {
        uint32_t t;
        for (t = 0; t < 4u; t++) if (P.feg_prm[t]) {
            for (i = 0; i < 64u; i++) v[i] = (float)P.feg[t][i * 3u] / 255.0f;
            curve(v, 64, 4, 232, y0, h, P.feg_on[t] ? TC[t] : COL_LN);
        }
    }
}
static void draw_top(void)
{
    const page_t *pg = &PAGES[page_now()];
    uint32_t i, n = SEC_AT[ui.sec + 1u] - SEC_AT[ui.sec];
    char t[24];
    cv_begin(240, 96, COL_BG);
    draw_head();
    cv_rect(0, 42, 240, 15, COL_OR);     /* the section */
    draw_graph(ui.seq || ui.saving ? G_SCOPE : pg->g, 59, 35);
    if (ui.saving) cv_text(6, 42, &FONT_XS, "SAVE TO: PRESET   NAME: K1 K2", COL_INK);
    else if (ui.seq) { char u[6]; t[0] = 0; cat(t, TRK[cur_trk]); cat(t, "  STEP "); itoa_(ui.step + 1, u); cat(t, u); cv_text(6, 42, &FONT_XS, t, COL_INK); }
    else {
        t[0] = 0; cat(t, pg->nm);
        if (pg->p == 108u) { char u[6]; cat(t, " "); itoa_(ui.mtx + 1, u); cat(t, u); }
        if (ui.sec == S_GLO) { char u[12]; cat(t, "  CPU "); itoa_((int32_t)plat_cpu_pct(), u); cat(t, u); if (plat_xruns()) { cat(t, " LATE "); itoa_((int32_t)plat_xruns(), u); cat(t, u); } }
        cv_text(6, 42, &FONT_XS, t, COL_INK);
        for (i = 0; i < n; i++) cv_rect(236 - (int32_t)(n - i) * 9, 47, 6, 5, i == ui.page[ui.sec] ? COL_INK : RGB(184, 124, 36));
    }
    cv_blit(0, 0);
}
static void draw_params(void)
{
    uint32_t k;
    char t[24];
    int lit = ui.rk_t && plat_ms() - ui.rk_t < 700u;
    cv_begin(240, 76, COL_SIL);
    if (ui.saving) {
        int32_t x = 8, i;
        int used = user_ok((uint32_t)ui.slot);
        cv_rect(8, 9, 7, 5, used ? COL_REC : COL_SH);
        cv_text(20, 4, &FONT_XS, used ? "IN USE" : "EMPTY", COL_INK);
        for (i = 0; i < 10; i++) {
            t[0] = P.name[i] < 32 ? ' ' : P.name[i]; t[1] = 0;
            cv_rect(x, 26, 20, 26, i == ui.name_at ? COL_OR : COL_HI);
            txt_c(x + 10, 30, &FONT_B, t, COL_INK);
            x += 22;
        }
        cv_blit(0, 96);
        return;
    }
    for (k = 0; k < 4u; k++) {
        int32_t x = (int32_t)k * 60, cx = x + 30, v, lo, hi;
        const prm_t *q = ui.seq ? 0 : page_prm(k);
        int now_ = lit && ui.rk == k;
        if (k) cv_rect(x, 4, 1, 68, COL_SH);
        if (ui.seq) {
            const uint8_t *s = P.seq[cur_trk];
            uint32_t i = ui.step;
            int32_t g = s[Q_GATEH + i] << 7 | s[Q_GATEL + i], pi = s[Q_PITCH + i] > 63 ? s[Q_PITCH + i] - 128 : s[Q_PITCH + i];
            static const char *const N[4] = {"NOTE", "VELO", "GATE", "PITCH"};
            if (k == 3u && !cur_trk) continue;
            txt_c(cx, 1, &FONT_XS, k == 0 && cur_trk ? "SOUND" : N[k], now_ ? COL_REC : COL_INK);
            if (k == 0) { if (cur_trk) inst_name(s[Q_NOTE + i], t); else note_name(s[Q_NOTE + i], t); }
            else if (k == 1u) itoa_(s[Q_VEL + i], t);
            else if (k == 2u) { itoa_((g + 1) * 100 / 64, t); cat(t, "%"); }
            else sgn(pi, t);
            v = k == 0 ? s[Q_NOTE + i] : k == 1u ? s[Q_VEL + i] : k == 2u ? clamp(g / 2, 0, 127) : pi + 64;
            knob(cx, 37, (float)v * (1.0f / 127.0f), -1.0f, k == 3u, now_);
            txt_c(cx, 57, text_w(&FONT_B, t) > 58 ? &FONT_XS : &FONT_B, t, s[Q_MUTE + i] ? COL_GRY : COL_INK);
            continue;
        }
        if (!q) continue;
        v = prm_get(&P, q);
        prm_text(q, v, t);
        {
            const char *nm = q->nm;
            if (q->kind == K_EL && P.el[E_WAVE1] >= 4u && !P.el[E_SYNC]) { if (q->at == E_PW1) nm = "MIX"; if (q->at == E_PWMD1) { nm = "DETUNE"; t[0] = 0; itoa_(v, t); } }
            if (q->kind == K_EL && P.el[E_WAVE2] >= 4u && q->at == E_PWMD2) nm = "X-MOD";
            txt_c(cx, 1, &FONT_XS, nm, now_ ? COL_REC : COL_INK);
        }
        lo = q->kind == K_BPM ? 200 : q->lo; hi = q->kind == K_BPM ? 3000 : q->hi;
        knob(cx, 37, (float)(v - lo) / (float)(hi - lo), q->kind == K_SET ? -1.0f : (float)(prm_get(&orig, q) - lo) / (float)(hi - lo),
             q->fmt == F_SGN || q->fmt == F_SG2 || q->fmt == F_PAN || q->fmt == F_DW || q->fmt == F_EQG, now_);
        txt_c(cx, 57, text_w(&FONT_B, t) > 58 ? &FONT_XS : &FONT_B, t, COL_INK);
    }
    cv_blit(0, 96);
}
static void draw_seq(void)
{
    uint32_t i, t;
    char b[8];
    cv_begin(240, 68, COL_SIL);
    cv_rect(0, 0, 240, 2, COL_BG);
    for (t = 0; t < 4u; t++) {           /* the tracks: black buttons, the one in hand with its LED */
        int32_t x = 4 + (int32_t)t * 38;
        int m = P.mute >> t & 1u;
        cv_rect(x, 5, 35, 17, COL_BLK);
        cv_rect(x + 9, 5, 17, 3, t == cur_trk ? COL_REC : COL_OFF);
        b[0] = t ? 'R' : 'S'; b[1] = t ? (char)('0' + t) : 'Y'; b[2] = t ? 0 : 'N'; b[3] = 0;
        if (m) { b[0] = 'M'; b[1] = t ? (char)('0' + t) : 'S'; b[2] = 0; }
        txt_c(x + 17, 7, &FONT_XS, b, m ? COL_GRY : COL_HI);
    }
    cv_text(160, 5, &FONT_XS, "S1", P.scene == 0 ? COL_REC : COL_INK);
    cv_rect(177, 12, 42, 3, COL_SH);
    cv_rect(177, 12, 1 + (int32_t)P.scene * 40 / 127, 3, COL_OR);
    cv_rect(176 + (int32_t)P.scene * 38 / 127, 7, 6, 13, COL_BLK);
    cv_text(223, 5, &FONT_XS, "S2", P.scene == 127 ? COL_REC : COL_INK);
    for (i = 0; i < 16u; i++) {
        const uint8_t *q = P.seq[cur_trk];
        int32_t x = 4 + (int32_t)i * 14 + (int32_t)(i >> 2) * 3, h = 5 + q[Q_VEL + i] * 25 / 127;
        int on = !q[Q_MUTE + i] && q[Q_VEL + i], here = EV.playing && EV.step == i;
        if (i >= P.beat) { cv_rect(x, 42, 12, 1, COL_SH); continue; }
        cv_rect(x, 26, 12, 34, here ? COL_INK : COL_GRY);   /* a button lit red from below, as hard as it is played */
        cv_rect(x + 1, 27, 10, 32, here ? COL_HI : on ? RGB(255, 206, 202) : RGB(176, 188, 204));
        if (on) cv_rect(x + 1, 59 - h, 10, h, COL_REC);
        if (ui.seq && ui.step == i) cv_rect(x, 62, 12, 4, COL_OR);
    }
    cv_blit(0, 172);
}
void app_ui_init(void)
{
    touch_on(1);
    plat_usb_audio_full(1);
    lcd_fill(0, 0, 240, 240, COL_BG);
    ui.redraw = 1;
}
static void speaker(void)                /* AUTO: while a phone or a computer records, the FM-1 itself rests */
{
    static uint8_t was = 9;
    uint8_t q = set.speaker == 2u || (set.speaker == 0u && plat_usb_audio_rec());
    if (q != was) { was = q; ui.redraw = 1; }
    spk_quiet = q;
}
void app_frame(void)
{
    static uint32_t last_step, last_scope, last_bpm;
    uint32_t now = plat_ms();
    input();
    { uint32_t k; for (k = 0; k < 24u && sysex_take(); k++) sysex_do(); }
    speaker();
    phone_tick(now);
    if (pc_ask >= 0) { pat_ask(clamp(pc_ask, 0, (int32_t)NPAT - 1)); pc_ask = -1; }
    if (eng_loaded != ui.loaded) {       /* the pattern asked for has come in */
        ui.loaded = eng_loaded;
        ui.pat = ui.want; ui.dirty = 0; orig = P; eng_feg_rec = 0;
        ui.redraw = 1;
    }
    if (ann_on() && ann_where()) { char t[40]; pat_name(ui.pat, t); cat(t, " "); cat(t, PAGES[SEC_AT[ui.sec] + ui.page[ui.sec]].nm); ann_say(t, 0, ANN_NOW); }
    ann_tick(now);
    if (ui.msg_until && now >= ui.msg_until) { ui.msg_until = 0; ui.redraw = 1; }
    if (ui.rk_t && now - ui.rk_t > 700u) { ui.rk_t = 0; ui.redraw = 1; }
    if (led.q && now - led.t >= 1500u) { led.q = 0; ui.redraw = 1; }
    if (EV.bpm10 != last_bpm) { last_bpm = EV.bpm10; ui.redraw = 1; }
    if (ui.redraw) { ui.redraw = 0; draw_top(); draw_params(); draw_seq(); last_scope = now; last_step = EV.step | (uint32_t)EV.playing << 8; }
    else if ((EV.step | (uint32_t)EV.playing << 8) != last_step) { last_step = EV.step | (uint32_t)EV.playing << 8; draw_seq(); }
    else if (now - last_scope >= 50u && (EV.vmask || EV.playing || eng_feg_rec)) { last_scope = now; draw_top(); }
}
void app_init(void)
{
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != 0x35415053u) {
        set.magic = 0x35415053u; set.speaker = 0; set.vel = 0; set.sync_out = 1;
    }
    eng_init();
    if (plat_cpu2_set(1) == 0) { eng_cpu2_run = cpu2_go; eng_cpu2_wait = plat_cpu2_wait; }
    pat_read(0, &P);
    orig = P;
    ui.pat = ui.want = 0;
}
#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    if (!strncmp(what, "el", 2)) *got = P.el[atoi(what + 2)];
    else if (!strncmp(what, "seq", 3)) *got = P.seq[cur_trk][atoi(what + 3)];
    else if (!strcmp(what, "pat")) *got = ui.pat;
    else if (!strcmp(what, "playing")) *got = EV.playing;
    else if (!strcmp(what, "scene")) *got = P.scene;
    else if (!strcmp(what, "bpm")) *got = (int)EV.bpm10;
    else if (!strcmp(what, "dirty")) *got = ui.dirty;
    else if (!strcmp(what, "fegprm")) *got = P.feg_prm[0];
    else if (!strcmp(what, "bar")) *got = (int)EV.bar;
    else if (!strcmp(what, "vmask")) *got = EV.vmask;
    else return 0;
    return 1;
}
#endif
