/* SPDX-License-Identifier: MPL-2.0 */
/* APM-5: the panel, the screen, MIDI and the patterns in flash, around dsp/engine.c. Part of the unity build. */
#include "knob.h"
#include "dsp/engine.h"
#include "patterns.h"
#include "fastmath.h"

#define NFACT ((uint32_t)(sizeof FACT / sizeof FACT[0]))
#define NPAT (NFACT + NUSER)

/* -------------------------------------------------------------- parameters --- */
enum { K_NONE, K_EL, K_EL2, K_PAT, K_PART, K_FX, K_BPM, K_GATE, K_MTX, K_SET };
enum { F_NUM, F_SGN, F_SG2, F_RES, F_WAVE1, F_WAVE2, F_LFO, F_SRC, F_FM2, F_PWS, F_SYNC, F_VSW, F_FT, F_KEY, F_ON, F_AMP, F_HZ,
       F_FXT, F_PAN, F_MS, F_MP, F_FEG, F_LEN, F_LOOP, F_TRIG, F_BPM, F_PCT, F_FMA, F_DW, F_GAIN, F_POR, F_EQG, F_OCT, F_Q, F_DIR,
       F_ROLL, F_TRK, F_SPK, F_ASG, F_SW, F_MET, F_RTYP, F_CLK, F_MCT, F_CCIO, F_OFF, F_MCH, F_USB, F_ROOM, F_VOI };
typedef struct { const char *nm; uint8_t kind; uint16_t at; uint8_t lo; uint16_t hi; uint8_t fmt, feg; } prm_t;
#define EL(n, a, lo, hi, f, g) {n, K_EL, a, lo, hi, f, g}
#define E7(n, a, f, g) {n, K_EL, a, 0, 127, f, g}
#define PO(m) ((uint16_t)__builtin_offsetof(pat_t, m))
#define PT(n, m, lo, hi, f) {n, K_PAT, PO(m), lo, hi, f, 0}
static struct { uint32_t magic; uint8_t speaker, vel, sync_out, metro, roll, protect, clk, mctl;   /* these twelve bytes as 0.1 kept them */
                uint8_t ccio, notes, ch[4], usb, room, voice, rsv[3]; } set;
enum { SET_SPK, SET_VEL, SET_CLKO, SET_LEAD, SET_ROLL, SET_PROT, SET_CLK, SET_MCTL, SET_CC, SET_NOTES, SET_CH, SET_USB = SET_CH + 4, SET_ROOM, SET_VOICE };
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
    {"CUT R1", K_PART, 1 * 8 + M_CUT, 0, 127, F_SGN, 0}, {"CUT R2", K_PART, 2 * 8 + M_CUT, 0, 127, F_SGN, 0}, {"CUT R3", K_PART, 3 * 8 + M_CUT, 0, 127, F_SGN, 0}, {"FINISH", K_SET, SET_ROOM, 0, 1, F_ROOM, 0},
    {"RES R1", K_PART, 1 * 8 + M_RES, 0, 127, F_SGN, 0}, {"RES R2", K_PART, 2 * 8 + M_RES, 0, 127, F_SGN, 0}, {"RES R3", K_PART, 3 * 8 + M_RES, 0, 127, F_SGN, 0}, {"VOICED", K_SET, SET_VOICE, 0, 2, F_VOI, 0},
    {"PAN R1", K_PART, 1 * 8 + M_PAN, 0, 127, F_PAN, 0}, {"PAN R2", K_PART, 2 * 8 + M_PAN, 0, 127, F_PAN, 0}, {"PAN R3", K_PART, 3 * 8 + M_PAN, 0, 127, F_PAN, 0}, {0, 0, 0, 0, 0, 0, 0},
    /* 132 Free EG */
    PT("TRACK 1", feg_prm[0], 0, 64, F_FEG), PT("TRACK 2", feg_prm[1], 0, 64, F_FEG), PT("TRACK 3", feg_prm[2], 0, 64, F_FEG), PT("TRACK 4", feg_prm[3], 0, 64, F_FEG),
    PT("1", feg_on[0], 0, 1, F_ON), PT("2", feg_on[1], 0, 1, F_ON), PT("3", feg_on[2], 0, 1, F_ON), PT("4", feg_on[3], 0, 1, F_ON),
    PT("LENGTH", feg_len, 2, 0x60, F_LEN), PT("LOOP", feg_loop, 0, 4, F_LOOP), PT("TRIGGER", feg_trig, 0, 3, F_TRIG), {0, 0, 0, 0, 0, 0, 0},
    /* 144 the AN200's Utility and MIDI setup */
    {"LEAD-IN", K_SET, SET_LEAD, 0, 2, F_MET, 0}, {"ROLL", K_SET, SET_ROLL, 0, 2, F_RTYP, 0}, {"PROTECT", K_SET, SET_PROT, 0, 1, F_ON, 0}, {"CLOCK", K_SET, SET_CLK, 0, 1, F_CLK, 0},
    {"SYNTH", K_SET, SET_CH, 1, 17, F_MCH, 0}, {"RHY 1", K_SET, SET_CH + 1, 1, 17, F_MCH, 0}, {"RHY 2", K_SET, SET_CH + 2, 1, 17, F_MCH, 0}, {"RHY 3", K_SET, SET_CH + 3, 1, 17, F_MCH, 0},
    {"START", K_SET, SET_MCTL, 0, 3, F_MCT, 0}, {"KNOBS", K_SET, SET_CC, 0, 1, F_CCIO, 0}, {"NOTES", K_SET, SET_NOTES, 0, 1, F_OFF, 0}, {"USB OUT", K_SET, SET_USB, 0, 1, F_USB, 0},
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
    {"PLAY", 112, G_SCOPE}, {"PLAY, SETUP", 116, G_NONE}, {"RHYTHM CUTOFF", 120, G_NONE}, {"RHYTHM RESO", 124, G_NONE}, {"RHYTHM PAN", 128, G_NONE}, {"UTILITY", 144, G_NONE}, {"MIDI CHANNELS", 148, G_NONE}, {"MIDI IN AND OUT", 152, G_NONE},
    {"FREE EG", 132, G_FREE}, {"FREE EG ON", 136, G_FREE}, {"FREE EG PLAY", 140, G_FREE},
};
enum { S_HOME, S_FX, S_ENV, S_LFO, S_EDIT, S_GLO, S_FREE, NSEC };
static const uint8_t SEC_AT[NSEC + 1] = {0, 3, 9, 13, 16, 28, 36, 39};
enum { V_PAGE, V_SONG, V_COPY };           /* the screen: a section's pages, or one of these */
enum { KM_PLAY, KM_SEL, KM_KEY };          /* the keys: notes, Pattern Select, Transpose (or, with ui.seq, the steps) */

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
    uint8_t view, km, spage, take;       /* spage: the Song screen's page; take: what COPY takes */
    int32_t from;                        /* the pattern COPY takes it from */
    int32_t voice;                       /* the pattern the synth's voice was taken from; -1: this one's own */
    uint8_t home, rolling;               /* HOME held: 1 + the page it had, PRESETS picks voices; SEL and PLAY held */
    uint8_t khold, kturn;                /* Pattern Select: a key held, and whether it was given another pattern */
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
static int slot_ok(uint32_t at, uint32_t magic, uint32_t n);
static int user_ok(uint32_t s) { return s < NUSER && slot_ok(USER_AT(s), PAT_MAGIC, sizeof(pat_t)); }
static void pat_read(int32_t n, pat_t *p)
{
    if (n < (int32_t)NFACT) {            /* a factory pattern: what differs from the default */
        const uint8_t *d = FACT_DATA + FACT[n];
        uint8_t *b = (uint8_t *)p, *q;
        uint32_t t, i, v = 0, l = 0, h = 0, sc = 0;
        pat_default(p);
        for (t = 0; t < 4u; t++) {       /* the steps that play: note, velocity, length; bit 7: the last two as before */
            uint32_t m = (uint32_t)d[0] | (uint32_t)d[1] << 8, c;
            d += 2; q = p->seq[t];
            for (i = 0; i < 16u; i++) if (m >> i & 1u) {
                c = *d++;
                if (c < 128u) { v = *d++; l = *d++; h = v & 128u ? *d++ : 0u; }
                q[Q_NOTE + i] = c & 127u; q[Q_VEL + i] = v & 127u; q[Q_GATEL + i] = (uint8_t)l; q[Q_GATEH + i] = (uint8_t)h; q[Q_MUTE + i] = 0;
            }
        }
        for (;;) {
            uint32_t at = (uint32_t)d[0] | (uint32_t)d[1] << 8, k = d[2];
            if (at >= PO(sc) && !sc) { sc = 1; scene_store(p, 0); scene_store(p, 1); }   /* the Scenes: the voice as it is, but for .. */
            if (at == 0xFFFFu) break;
            d += 3;
            if (k > 250u) { k = *d++; for (i = 0; i < k; i++) b[at + i] = *d; d++; }   /* a run of one value */
            else for (i = 0; i < k; i++) b[at + i] = *d++;
        }
        for (t = 0; t < 4u; t++) for (i = 0, q = p->seq[t]; i < 16u; i++) if (q[Q_MUTE + i]) {   /* a step that is off waits with what plays before it: switched on, it fits */
            static const uint8_t A[5] = {Q_NOTE, Q_VEL, Q_GATEL, Q_GATEH, Q_PITCH};
            uint32_t j = 1, k;
            while (j < 16u && q[Q_MUTE + ((i - j) & 15u)]) j++;
            if (j < 16u) for (k = 0; k < 5u; k++) q[A[k] + i] = q[A[k] + ((i - j) & 15u)];
        }
    } else if (user_ok((uint32_t)n - NFACT)) {
        const uint8_t *d = plat_data(USER_AT((uint32_t)n - NFACT));
        uint32_t i;
        for (i = 0; i < sizeof *p; i++) ((uint8_t *)p)[i] = d[i];
    } else pat_default(p);
}
static int8_t trans;                     /* Transpose: the pattern as it plays, this much higher */
static void ov_none(void) { eng_ov.on = 64; eng_ov.pitch = trans; }   /* no Song sets anything over it */
static void pat_ask(int32_t n)           /* asked for: at the bar's end, or now when nothing plays */
{
    ui.want = n;
    eng_next_ready = 0;
    ov_none();
    pat_read(n, &P_next);
    eng_next_ready = 1;
    ui.redraw = 1;
}
static uint8_t secbuf[4096];
static uint8_t roll_len(uint32_t type) { return type == 0 ? 1u : type == 1u ? P.beat == 12u ? 3u : 2u : 4u; }   /* Lo, Mid, Hi */
static uint32_t slot_sum(const uint8_t *p, uint32_t n) { uint32_t s = 0x811C9DC5u, i; for (i = 0; i < n; i++) s = (s ^ p[i]) * 16777619u; return s; }
static int slot_ok(uint32_t at, uint32_t magic, uint32_t n)
{
    const uint8_t *d = plat_data(at);
    return d && ((uint32_t)d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16 | (uint32_t)d[3] << 24) == magic &&
           ((uint32_t)d[2044] | (uint32_t)d[2045] << 8 | (uint32_t)d[2046] << 16 | (uint32_t)d[2047] << 24) == slot_sum(d, n);
}
static int slot_save(uint32_t where, uint32_t magic, const uint8_t *b, uint32_t n)   /* 2 KB, two to a sector: magic, b, .., a sum */
{
    uint32_t sec = where & ~4095u, i, c, at = where & 2048u;
    const uint8_t *d = plat_data(sec);
    if (!d) return -1;
    for (i = 0; i < 4096u; i++) secbuf[i] = d[i];
    for (i = 0; i < 2048u; i++) secbuf[at + i] = i < 4u ? (uint8_t)(magic >> (8u * i)) : i < n ? b[i - 4u] : 0u;
    c = slot_sum(secbuf + at, n);
    for (i = 0; i < 4u; i++) secbuf[at + 2044u + i] = (uint8_t)(c >> (8u * i));
    if (plat_data_erase(sec)) return -1;
    for (i = 0; i < 4096u; i += 256u) if (plat_data_write(sec + i, secbuf + i, 256u)) return -1;
    return slot_ok(where, magic, n) ? 0 : -1;
}
static int pat_save(uint32_t s) { return set.protect ? -2 : slot_save(USER_AT(s), PAT_MAGIC, (const uint8_t *)&P + 4, sizeof P); }
static pat_t tmpp;                       /* another pattern, read to look at or to take from */
enum { T_VOICE = 1, T_SYN = 2, T_R1 = 4, T_R2 = 8, T_R3 = 16, T_CLR = 32 };
static void take(int32_t n, uint32_t what)   /* Copy Voice, Copy Sequence, a rhythm: from pattern n into this one, heard at once */
{
    const uint8_t *a = (const uint8_t *)&tmpp;
    uint8_t *b = (uint8_t *)&P;
    uint32_t i, t, f;
    pat_read(n, &tmpp);
    f = plat_lock();
    if (what & T_VOICE) ui.voice = n == ui.pat ? -1 : n;
    if (what & T_VOICE) {                /* the voice as Yamaha has it (common, element, Scenes, Free EG), and its place in the mix */
        for (i = PO(cat); i < PO(beat); i++) b[i] = a[i];
        for (i = PO(gain); i < PO(mute); i++) b[i] = a[i];
        for (i = 0; i < M_SIZE; i++) P.part[0][i] = tmpp.part[0][i];
        for (i = PO(el); i < PO(seq); i++) b[i] = a[i];
        for (i = PO(feg); i < sizeof P; i++) b[i] = a[i];
    }
    for (t = 0; t < 4u; t++) if (what >> (t + 1u) & 1u) {
        if (what & T_CLR) { for (i = 0; i < 16u; i++) P.seq[t][Q_MUTE + i] = 1; continue; }
        for (i = 0; i < Q_SIZE; i++) P.seq[t][i] = tmpp.seq[t][i];
        if (t) for (i = 0; i < M_SIZE; i++) P.part[t][i] = tmpp.part[t][i];
        P.mute &= (uint8_t)~(1u << t);
    }
    plat_unlock(f);
    ui.dirty = 1; ui.redraw = 1;
}
static void voice_turn(int32_t e)        /* the synth's voice alone, out of the next pattern that has one */
{
    int32_t n = ui.voice >= 0 ? ui.voice : ui.pat, k;
    char t[24], u[8];
    do n += e > 0 ? 1 : -1; while (n >= (int32_t)NFACT && n < (int32_t)NPAT && !user_ok((uint32_t)n - NFACT));
    if (n < 0 || n >= (int32_t)NPAT) return;
    take(n, T_VOICE);
    t[0] = 0; cat(t, "VOICE "); pat_name(n, u); cat(t, u);
    { char w[12]; for (k = 0; k < 10; k++) w[k] = tmpp.name[k] < 32 ? ' ' : tmpp.name[k]; w[10] = 0; app_say(t, w); }
}
static void steps_move(uint32_t t, int32_t e)   /* Move Step: the track starts e steps earlier (e < 0) or later */
{
    uint32_t len = P.beat == 8u || P.beat == 12u ? P.beat : 16u, i, k, f = plat_lock();
    static const uint8_t A[6] = {Q_NOTE, Q_VEL, Q_GATEL, Q_PITCH, Q_GATEH, Q_MUTE};
    uint8_t w[16];
    for (k = 0; k < 6u; k++) {
        uint8_t *q = P.seq[t] + A[k];
        for (i = 0; i < len; i++) w[(uint32_t)((int32_t)i + e + 64 * (int32_t)len) % len] = q[i];
        for (i = 0; i < len; i++) q[i] = w[i];
    }
    plat_unlock(f);
    ui.dirty = 1; ui.redraw = 1;
}
static void steps_pitch(uint32_t t, int32_t e)   /* Transpose Pattern, for a track */
{
    uint32_t i;
    uint8_t *q = P.seq[t];
    for (i = 0; i < 16u; i++) {
        if (t) { int32_t v = q[Q_PITCH + i] > 63 ? q[Q_PITCH + i] - 128 : q[Q_PITCH + i]; q[Q_PITCH + i] = (uint8_t)(clamp(v + e, -64, 24) & 127); }
        else q[Q_NOTE + i] = (uint8_t)clamp(q[Q_NOTE + i] + e, 0, 127);
    }
    ui.dirty = 1; ui.redraw = 1;
}

/* ------------------------------------------------------------ Songs, Pattern Select --- */
/* Ten Songs of 256 measures. A measure names a pattern, or none ("----": the one before goes on), or the End; and what it
 * sets over the pattern: pitch, tempo, beat, swing, gate time, the way it runs, the mutes. 0 sets nothing: as it was. */
enum { W_PAT, W_PIT, W_BPL, W_BPH, W_SWG, W_GAT, W_MUT, W_N };   /* pattern code; 1..49; tempo x 10, its low byte; its high four, the beat 16 12 8 as 1..3 << 4, forward 1 or back 2 << 6; 50..83; 1..200; 128 + mutes */
#define NMEAS 256
#define SONG_MAGIC 0x35474E53u           /* "SNG5" */
#define SONG_SZ (4u + NMEAS * W_N)
#define C_END 255u
static uint8_t song[NMEAS][W_N] __attribute__((aligned(4)));
static struct { uint8_t n, run, loop, dirty, jump, ready; int32_t at, cur, next; } sg;
static uint32_t pcode(int32_t n) { return n < (int32_t)NFACT ? (uint32_t)n + 1u : 127u + (uint32_t)n - NFACT; }
static int32_t pnum(uint32_t c) { return c == 0 || c == C_END ? -1 : c < 127u ? (c <= NFACT ? (int32_t)c - 1 : 0) : (int32_t)(NFACT + c - 127u); }
static struct { uint32_t magic; uint8_t k[36]; } kmap;   /* Pattern Select's keys: C2 .. B4 */
static uint32_t kmap_t;
static uint16_t psq[64];                 /* the patterns asked for one after another */
static uint32_t psq_n;
enum { EV_PIT, EV_BPM, EV_SWG, EV_GAT, EV_BEAT, EV_DIR, EV_MUT, NEV };
static int32_t ev_get(const uint8_t *m, uint32_t k)   /* 0: none */
{
    int32_t v;
    switch (k) {
    case EV_PIT: return clamp(m[W_PIT], 0, 49);
    case EV_BPM: v = m[W_BPL] | (m[W_BPH] & 15) << 8; return v ? clamp(v, 200, 3000) : 0;
    case EV_SWG: return m[W_SWG] ? clamp(m[W_SWG], 50, 83) : 0;
    case EV_GAT: return clamp(m[W_GAT], 0, 200);
    case EV_BEAT: return m[W_BPH] >> 4 & 3;
    case EV_DIR: v = m[W_BPH] >> 6; return v > 2 ? 0 : v;
    default: return m[W_MUT] & 128 ? m[W_MUT] & 143 : 0;
    }
}
static void ev_set(uint8_t *m, uint32_t k, int32_t v)
{
    switch (k) {
    case EV_PIT: m[W_PIT] = (uint8_t)v; break;
    case EV_BPM: m[W_BPL] = (uint8_t)v; m[W_BPH] = (uint8_t)((m[W_BPH] & 0xF0) | (v >> 8 & 15)); break;
    case EV_SWG: m[W_SWG] = (uint8_t)v; break;
    case EV_GAT: m[W_GAT] = (uint8_t)v; break;
    case EV_BEAT: m[W_BPH] = (uint8_t)((m[W_BPH] & 0xCF) | (v & 3) << 4); break;
    case EV_DIR: m[W_BPH] = (uint8_t)((m[W_BPH] & 0x3F) | (v & 3) << 6); break;
    default: m[W_MUT] = (uint8_t)v;
    }
}
static int32_t song_len(void) { int32_t i; for (i = 0; i < NMEAS && song[i][W_PAT] != C_END; i++) {} return i; }
static int32_t song_state(int32_t k, eng_ov_t *o)   /* everything set up to measure k; the pattern there (-1: none named yet) */
{
    int32_t i, e, v, w[NEV] = {0}, pt = -1;
    for (i = 0; i <= k; i++) {
        v = pnum(song[i][W_PAT]);
        if (v >= 0) pt = v;
        for (e = 0; e < NEV; e++) { v = ev_get(song[i], (uint32_t)e); if (v) w[e] = v; }
    }
    o->on = 64;
    o->pitch = (int8_t)clamp((w[EV_PIT] ? w[EV_PIT] - 25 : 0) + trans, -24, 24);
    if (w[EV_BPM]) { o->on |= 1u; o->bpm10 = (uint16_t)w[EV_BPM]; }
    if (w[EV_GAT]) { o->on |= 2u; o->gate = (uint16_t)w[EV_GAT]; }
    if (w[EV_BEAT]) { o->on |= 4u; o->beat = w[EV_BEAT] == 1 ? 16 : w[EV_BEAT] == 2 ? 12 : 8; }
    if (w[EV_SWG]) { o->on |= 8u; o->swing = (uint8_t)w[EV_SWG]; }
    if (w[EV_DIR]) { o->on |= 16u; o->reverse = w[EV_DIR] == 2; }
    if (w[EV_MUT]) { o->on |= 32u; o->mute = w[EV_MUT] & 15; }
    return pt;
}
static void song_read(uint32_t n)        /* Song n from the flash; a blank one is all End */
{
    uint32_t i;
    const uint8_t *d = plat_data(SONG_AT + n * 2048u);
    uint8_t *w = (uint8_t *)song;
    int ok = slot_ok(SONG_AT + n * 2048u, SONG_MAGIC, SONG_SZ);
    sg.n = (uint8_t)n; sg.cur = 0; sg.dirty = 0;
    for (i = 0; i < NMEAS * W_N; i++) w[i] = ok ? d[4u + i] : i % W_N == W_PAT ? C_END : 0;
    if (!ok && n < sizeof DEMO / sizeof DEMO[0]) {   /* a factory Song: pattern, times, pitch, mutes */
        const uint8_t *q = DEMO_DATA + DEMO[n];
        uint32_t k = 0, j;
        ev_set(song[0], EV_BPM, q[0] * 10); q++;
        for (; q[0]; q += 4) for (j = 0; j < q[1] && k < NMEAS; j++, k++) { song[k][W_PAT] = j ? 0 : q[0]; if (!j) { song[k][W_PIT] = q[2]; song[k][W_MUT] = q[3]; } }
    }
    ui.redraw = 1;
}
static int song_save(void) { int e = set.protect ? -2 : slot_save(SONG_AT + sg.n * 2048u, SONG_MAGIC, song[0], SONG_SZ); if (!e) sg.dirty = 0; return e; }
static void song_again(void)             /* the measure to come may have changed: worked out anew */
{
    uint32_t f = plat_lock();
    if (sg.run && eng_loaded == ui.loaded && eng_next_ready && eng_next_ready != 4u) { eng_next_ready = 0; sg.ready = 0; }
    plat_unlock(f);
    ui.redraw = 1;
}
static void song_edit(void) { sg.dirty = 1; song_again(); }
static void song_pat(int32_t k, uint32_t c)   /* a pattern (or "----", or the End) into measure k */
{
    int32_t i;
    if (c != C_END) for (i = song_len(); i < k; i++) if (song[i][W_PAT] == C_END) song[i][W_PAT] = 0;
    song[k][W_PAT] = (uint8_t)c;
    song_edit();
}
static void song_shift(int32_t k, int ins)   /* Insert Pattern, Delete Pattern */
{
    int32_t i, j;
    if (ins) for (i = NMEAS - 1; i > k; i--) for (j = 0; j < W_N; j++) song[i][j] = song[i - 1][j];
    else for (i = k; i < NMEAS - 1; i++) for (j = 0; j < W_N; j++) song[i][j] = song[i + 1][j];
    i = ins ? k : NMEAS - 1;
    for (j = 0; j < W_N; j++) song[i][j] = 0;
    if (!ins) song[i][W_PAT] = C_END;
    song_edit();
}
static void song_play(int32_t from)      /* from a measure, with all that was set before it */
{
    int32_t p;
    if (from >= song_len()) from = 0;
    if (!song_len()) { app_say("SONG", "IS EMPTY"); return; }
    eng_next_ready = 0; psq_n = 0;
    p = song_state(from, &eng_ov);
    if (p < 0) p = ui.pat;
    if (p == ui.pat && ui.dirty) P_next = P; else pat_read(p, &P_next);
    ui.want = p;
    sg.run = 1; sg.next = from; sg.ready = 1; sg.jump = 0;
    eng_next_ready = 4;
    ui.redraw = 1;
}
static void song_stop(void)
{
    if (!sg.run) return;
    sg.run = 0; eng_pitch = trans; ui.redraw = 1;
    if (!ui.dirty) pat_ask(ui.pat);      /* the pattern as it is itself, without the Song's settings */
}
static void song_tick(void)              /* the measure to come, made ready while this one plays */
{
    int32_t n, p;
    if (!sg.run) return;
    if (!EV.playing) { if (eng_next_ready != 4u) { eng_next_ready = 0; song_stop(); } return; }
    if (sg.ready || eng_next_ready) return;
    n = sg.loop || sg.jump ? sg.cur : sg.at + 1;
    sg.ready = 1;
    if (n >= song_len()) { sg.next = -1; eng_next_ready = 3; return; }
    sg.next = n;
    p = song_state(n, &eng_ov);
    if (p < 0 || p == ui.pat) { eng_next_ready = 2; return; }
    pat_read(p, &P_next);
    ui.want = p;
    eng_next_ready = 1;
}
static void transpose(int32_t v)         /* Transpose: heard at once, over a Song's own pitch too */
{
    trans = (int8_t)clamp(v, -24, 24);
    if (sg.run) { eng_ov_t o; song_state(sg.at, &o); eng_pitch = o.pitch; song_again(); }
    else { eng_pitch = trans; if (eng_ov.on == 64u) eng_ov.pitch = trans; }
}
static void psel(int32_t n)              /* Pattern Select: now, next, or after those already asked for */
{
    sg.run = 0;
    if (!EV.playing) { psq_n = 0; pat_ask(n); }
    else if (!eng_next_ready && !psq_n) { if (n == ui.pat) { ui.want = n; ov_none(); eng_next_ready = 2; } else pat_ask(n); }
    else if (psq_n < 64u) psq[psq_n++] = (uint16_t)n;
    ui.redraw = 1;
}
static void pat_go(int32_t n) { psq_n = 0; sg.run = 0; pat_ask(n); }   /* a pattern picked by hand: what was lined up is dropped */
static void pat_came(int fresh)          /* the pattern asked for has come in (or the same again) */
{
    uint32_t i;
    ui.pat = ui.want;
    if (fresh) { ui.dirty = 0; orig = P; eng_feg_rec = 0; ui.voice = -1; }
    if (sg.run) {
        if (sg.next < 0) { sg.at = 0; sg.cur = 0; }
        else { sg.at = sg.next; if (!sg.loop) sg.cur = sg.at; sg.jump = 0; }
        sg.ready = 0;
    } else if (psq_n) {
        int32_t n = psq[0];
        for (i = 1; i < psq_n; i++) psq[i - 1u] = psq[i];
        psq_n--;
        if (n == ui.pat && EV.playing) { ov_none(); eng_next_ready = 2; } else pat_ask(n);
    }
    ui.redraw = 1;
}
static void tap_tempo(void)              /* three or four taps, their mean */
{
    static uint32_t last, n, t0;
    uint32_t now = plat_ms();
    if (now - last > 2000u) { n = 0; t0 = now; }
    last = now;
    if (n >= 2u) { P.bpm10 = (uint16_t)clamp((int32_t)(600000u * n / (now - t0 ? now - t0 : 1u)), 200, 3000); ui.dirty = 1; }
    n++;
    { char t[12]; itoa_((P.bpm10 + 5) / 10, t); app_say("TAP", n > 2u ? t : ".."); }
}

/* ------------------------------------------------------------- parameter access --- */
static uint8_t *set_at(uint32_t i) { return &set.speaker + i; }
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
    case F_RTYP: PICK("LO", "MID", "HI"); break;
    case F_CLK: PICK("AUTO", "INT"); break;
    case F_MCT: PICK("ON", "OUT", "IN", "OFF"); break;
    case F_CCIO: PICK("NORM", "ALL"); break;
    case F_USB: PICK("FULL", "-6 DB"); break;
    case F_ROOM: PICK("ON", "OFF"); break;
    case F_VOI: PICK("AUTO", "SPKR", "FLAT"); break;
    case F_OFF: PICK("ON", "OFF"); break;
    case F_MCH: if (v > 16) cat(b, "OFF"); else itoa_(v, b); break;
    case F_MET: PICK("1 BAR", "2 BARS", "OFF"); break;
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
static void cc_out(const prm_t *q, int32_t v);
static volatile int32_t cc_scene = -1;   /* controllers asked for these: done by the main loop */
static volatile uint8_t cc_sane;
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
    cc_out(q, n);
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
#define PH_VER 4u                        /* 4: 36 user patterns, and what is saved lies elsewhere in the flash (app.h) */
static uint32_t phone;                   /* the USB session the app said hello in */
#define SONG_O ((uint32_t)sizeof(pat_t)) /* after the pattern, the Song in hand and Pattern Select's keys, in the same way */
#define KEYS_O (SONG_O + NMEAS * W_N)
#define MEM_N (KEYS_O + 36u)
static uint8_t told[MEM_N] __attribute__((aligned(4)));   /* what the app has */
static uint8_t *mem(uint32_t o) { return o < SONG_O ? (uint8_t *)&P + o : o < KEYS_O ? &song[0][o - SONG_O] : &kmap.k[o - KEYS_O]; }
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
static uint32_t mem_diff(uint32_t o)     /* the first byte from o on that the app has otherwise; MEM_N none */
{
    while (o < MEM_N) {
        uint32_t end = o < SONG_O ? SONG_O : o < KEYS_O ? KEYS_O : MEM_N;
        const uint8_t *a = mem(o), *b = told + o;
        while (o < end) {
            if (!(o & 3u)) while (o + 4u <= end && *(const uint32_t *)(const void *)a == *(const uint32_t *)(const void *)b) { a += 4; b += 4; o += 4u; }
            if (o >= end) break;
            if (*a != *b) return o;
            a++; b++; o++;
        }
    }
    return MEM_N;
}
static int ph_same(void) { return ph_sync >= MEM_N && mem_diff(4) >= MEM_N; }   /* the app has all of it */
static void ph_status(uint32_t now)
{
    static uint8_t last[56];
    static uint32_t at;
    uint8_t f[64];
    uint32_t n = ph_head(f, 1), i, d = 0;
    if (now - at < 30u) return;
    f[n++] = (uint8_t)((EV.playing ? 1u : 0u) | (eng_rec_on ? 2u : 0u) | (ui.dirty ? 4u : 0u) | (EV.clock_ext ? 8u : 0u) | (ph_same() ? 16u : 0u) | (spk_quiet ? 32u : 0u));
    f[n++] = EV.step;
    f[n++] = (uint8_t)(ui.pat >> 7); f[n++] = (uint8_t)(ui.pat & 127);
    f[n++] = (uint8_t)(ui.want >> 7); f[n++] = (uint8_t)(ui.want & 127);
    f[n++] = (uint8_t)(EV.bpm10 >> 7 & 127u); f[n++] = (uint8_t)(EV.bpm10 & 127u);
    f[n++] = cur_trk; f[n++] = ui.seq ? 127u : ui.view ? (uint8_t)(127u - ui.view) : (uint8_t)page_now(); f[n++] = eng_feg_rec; f[n++] = EV.vmask;
    f[n++] = eng_roll_n; f[n++] = (uint8_t)(EV.bar & 127u); f[n++] = PH_VER; f[n++] = ph_saved; f[n++] = (uint8_t)(ui.oct + 64);
    for (i = 0; i < 4u; i++) {           /* what the four knobs turn now: pattern bytes, 3FFF none */
        const prm_t *q = ui.seq || ui.saving || ui.view ? 0 : page_prm(i);
        uint32_t o = q ? prm_byte(q) : 0x3FFFu;
        f[n++] = (uint8_t)(o >> 7 & 127u); f[n++] = (uint8_t)(o & 127u);
    }
    {                                    /* a sum of the pattern: hands on both at once can cross on the cable, and the app asks again */
        static uint32_t sum;
        if (f[5] & 16u) for (sum = 7, i = 4; i < MEM_N; i++) sum = sum * 31u + told[i];   /* (the same, this moment) */
        f[n++] = (uint8_t)(sum >> 7 & 127u); f[n++] = (uint8_t)(sum & 127u);
    }
    f[n++] = (uint8_t)(plat_cpu_pct() & 127u);
    f[n++] = (uint8_t)((sg.run ? 1u : 0u) | (sg.loop ? 2u : 0u) | (sg.dirty ? 4u : 0u) | (ui.km == KM_SEL ? 8u : 0u) | (ui.km == KM_KEY ? 16u : 0u));
    f[n++] = sg.n;
    f[n++] = (uint8_t)(sg.at >> 7); f[n++] = (uint8_t)(sg.at & 127); f[n++] = (uint8_t)(sg.cur >> 7); f[n++] = (uint8_t)(sg.cur & 127);
    f[n++] = (uint8_t)psq_n; f[n++] = (uint8_t)(psq_n ? psq[0] >> 7 : 0); f[n++] = (uint8_t)(psq_n ? psq[0] & 127u : 0);
    f[n++] = (uint8_t)((ui.km == KM_KEY || !sg.run ? trans : eng_pitch) + 64); f[n++] = EV.lead; f[n++] = set.metro; f[n++] = (uint8_t)NFACT;
    { uint32_t v = ui.voice < 0 ? 0x3FFFu : (uint32_t)ui.voice; f[n++] = (uint8_t)(v >> 7); f[n++] = (uint8_t)(v & 127u); }   /* the synth's voice: out of which pattern */
    for (i = SET_ROLL; i <= SET_USB; i++) f[n++] = *set_at(i);
    for (i = 5; i < n; i++) if (i != 32u && f[i] != last[i - 5u]) d = 1;   /* (32: the load) */
    if (now - at < (d ? 30u : 400u)) return;
    for (i = 5; i < n; i++) last[i - 5u] = f[i];
    if (ph_send(f, n)) at = now;
}
static void ph_run(uint32_t from, uint32_t n)   /* pattern bytes to the app: each its top bit, then the other seven */
{
    uint8_t f[180];
    uint32_t k = ph_head(f, 4), i;
    f[k++] = (uint8_t)(from >> 7); f[k++] = (uint8_t)(from & 127u);
    for (i = 0; i < n; i++) { uint8_t v = *mem(from + i); f[k++] = v >> 7; f[k++] = v & 127u; told[from + i] = v; }
    if (!ph_send(f, k)) for (i = 0; i < n; i++) told[from + i] = (uint8_t)~told[from + i];   /* next time */
}
static struct { uint32_t n, at, len; uint8_t on; } dump;   /* a saved pattern or Song on its way to the phone */
static int slot_is(uint32_t n) { return n < NUSER || n - SONG_1 < NSONG; }
static uint32_t slot_at(uint32_t n) { return n < SONG_1 ? USER_AT(n) : SONG_AT + (n - SONG_1) * 2048u; }
static void dump_tick(void)
{
    uint8_t f[180];
    uint32_t k, i, c;
    while (dump.on && plat_sysex_room() >= 180u) {
        const uint8_t *d = plat_data(slot_at(dump.n));
        k = ph_head(f, 5);
        f[k++] = (uint8_t)(dump.n >> 7); f[k++] = (uint8_t)(dump.n & 127u); f[k++] = (uint8_t)(dump.at >> 7); f[k++] = (uint8_t)(dump.at & 127u);
        c = dump.len - dump.at; if (c > 80u) c = 80u;   /* nothing there: a frame with no bytes */
        for (i = 0; i < c; i++) { f[k++] = d[dump.at + i] >> 7; f[k++] = d[dump.at + i] & 127u; }
        if (!ph_send(f, k)) return;
        dump.at += c;
        if (dump.at >= dump.len) dump.on = 0;
    }
}
static int slot_write(uint32_t n)        /* what was staged into a slot; a pattern put right first */
{
    if (set.protect) return -2;
    if (n >= SONG_1) return slot_save(slot_at(n), SONG_MAGIC, bulk + 4, SONG_SZ);
    { uint32_t i; for (i = 0; i < sizeof tmpp; i++) ((uint8_t *)&tmpp)[i] = bulk[i]; }
    pat_sane(&tmpp);
    return slot_save(slot_at(n), PAT_MAGIC, (const uint8_t *)&tmpp + 4, sizeof tmpp);
}
static void phone_tick(uint32_t now)
{
    uint32_t i, k, m;
    if (!ph_on()) return;
    dump_tick();
    if (ph_ack != ph_acked) {
        uint8_t f[8];
        k = ph_head(f, 3);
        f[k++] = ph_ack & 127u;
        if (ph_send(f, k)) ph_acked = ph_ack;
    }
    ph_status(now);
    for (m = 0; m < 5u && ph_sync < MEM_N; m++) {
        k = MEM_N - ph_sync;
        if (k > 80u) k = 80;
        if (plat_sysex_room() < 2u * k + 24u) return;
        ph_run(ph_sync, k);
        ph_sync += k;
    }
    if (ph_sync < MEM_N) return;
    for (i = mem_diff(4), m = 0; i < MEM_N && m < 12u; i = mem_diff(i + 1u)) {
        k = i;
        while (k + 1u < MEM_N && k + 1u - i < 80u && (*mem(k + 1u) != told[k + 1u] || (k + 2u < MEM_N && *mem(k + 2u) != told[k + 2u]))) k++;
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
static const char *const TRK[4] = {"SYNTH", "RHYTHM 1", "RHYTHM 2", "RHYTHM 3"};
static void inst_name(uint32_t n, char *t);
static void phone_in(const uint8_t *p, uint32_t n)
{
    uint32_t v = n > 1u ? p[1] : 0u, v2 = n > 2u ? (uint32_t)p[1] << 7 | p[2] : 0u, i, f;
    ph_ack++;
    switch (p[0]) {
    case 0x10: phone = plat_usb_session(); ph_sync = 0; ph_ack = 1; ph_acked = 0; app_say("PHONE", "CONNECTED"); break;
    case 0x11: if (v == 3u) eng_top(); else eng_play(v == 2u ? !EV.playing : v == 1u); break;
    case 0x12: if (n > 2u) pat_go(clamp((int32_t)v2, 0, (int32_t)NPAT - 1)); break;
    case 0x13:
        if (n > 2u && v2 < NUSER) {
            char t[24];
            int32_t s = (int32_t)(v2 + NFACT);
            pat_name(s, t);
            if (pat_save(v2) == 0) { ui.pat = ui.want = s; ui.dirty = 0; orig = P; ph_saved = (ph_saved + 1u) & 127u; app_say("SAVED", t); }
            else app_say("SAVE", set.protect ? "PROTECTED" : "FAILED");
        }
        break;
    case 0x14: eng_roll_n = v == 1u || v == 2u || v == 4u ? roll_len(v >> 1) : 0u; break;
    case 0x15: eng_rec_on = v & 1u; eng_rec_track = cur_trk; ui.dirty = 1; break;
    case 0x16: eng_feg_rec = v & 15u; ui.dirty = 1; break;
    case 0x17:                           /* pattern bytes, written as they are */
        if (n < 5u) break;
        f = plat_lock();
        for (i = 0; 3u + 2u * i + 1u < n; i++) {
            uint32_t o = v2 + i;
            if (o < 4u || o >= MEM_N) continue;
            *mem(o) = told[o] = (uint8_t)((p[3u + 2u * i] & 1u) << 7 | (p[4u + 2u * i] & 127u));
        }
        plat_unlock(f);
        if (v2 >= KEYS_O) { kmap_t = plat_ms() | 1u; break; }
        if (v2 >= SONG_O) { song_edit(); break; }
        pat_sane(&P);
        ui.dirty = 1;
        if (n <= 8u && (led.q = prm_at(v2)) != 0) led.t = plat_ms();
        if (v2 >= PO(seq) + Q_SIZE && v2 < PO(feg)) {   /* a rhythm track's sounds: said on the screen */
            uint32_t t = (v2 - PO(seq)) / Q_SIZE, k = (v2 - PO(seq)) % Q_SIZE;
            if (k >= Q_NOTE && k + i <= Q_NOTE + 16u) { char b[16]; inst_name(P.seq[t][k], b); app_say(TRK[t], b); }
        }
        if (n <= 6u && v2 >= PO(seq) && v2 < PO(feg)) ui.step = (uint8_t)(((v2 - PO(seq)) % Q_SIZE - 6u) & 15u);
        break;
    case 0x18:                           /* the patterns' names, up to eight at a time */
        if (n > 3u) {
            uint8_t o[112];
            uint32_t k = ph_head(o, 2), c = p[3] > 8u ? 8u : p[3], j;
            if (v2 + c > NPAT) c = NPAT > v2 ? NPAT - v2 : 0;
            o[k++] = (uint8_t)(v2 >> 7); o[k++] = (uint8_t)(v2 & 127u); o[k++] = (uint8_t)c;
            for (i = 0; i < c; i++) {
                int ok = v2 + i < NFACT || user_ok(v2 + i - NFACT);
                if (ok) pat_read((int32_t)(v2 + i), &tmpp);
                o[k++] = (uint8_t)ok;
                for (j = 0; j < 10u; j++) o[k++] = ok && tmpp.name[j] >= 32 && tmpp.name[j] < 127 ? (uint8_t)tmpp.name[j] : 32u;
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
            pat_t *was = &tmpp;
            *was = P;
            f = plat_lock(); scene_apply(&P, v); plat_unlock(f);
            for (i = 4; i < PO(feg); i++) if (((const uint8_t *)was)[i] != ((const uint8_t *)&P)[i]) told[i] = ((const uint8_t *)&P)[i];
        }
        break;
    case 0x1C: scene_store(&P, v & 1u); P.scene = v & 1u ? 127 : 0; ui.dirty = 1; app_say("SCENE STORED", v & 1u ? "2" : "1"); break;
    case 0x1D: eng_next_ready = 0; psq_n = 0; sg.run = 0; pat_read(ui.pat, &tmpp); f = plat_lock(); P = tmpp; plat_unlock(f); ui.want = ui.pat; ui.dirty = 0; orig = P; ui.voice = -1; break;   /* at once */
    case 0x1E: ph_sync = 0; break;
    case 0x1F: if (n > 3u) take(clamp((int32_t)v2, 0, (int32_t)NPAT - 1), p[3]); break;
    case 0x20: if (v) song_play(v == 2u ? 0 : sg.cur); else eng_play(0); break;
    case 0x21: if (v < NSONG && (!sg.run || v != sg.n)) { if (sg.run) eng_play(0); song_read(v); } break;
    case 0x22: if (n > 2u && v2 < NMEAS) { sg.cur = (int32_t)v2; sg.jump = 1; song_again(); } break;
    case 0x23: app_say("SONG", song_save() ? set.protect ? "PROTECTED" : "FAILED" : "SAVED"); break;
    case 0x24: sg.loop = v & 1u; sg.jump = 0; if (sg.run) sg.cur = sg.at; song_again(); break;
    case 0x25: if (n > 2u) psel(clamp((int32_t)v2, 0, (int32_t)NPAT - 1)); break;
    case 0x26: psq_n = 0; break;
    case 0x27: if (n > 3u && v2 < NMEAS) song_shift((int32_t)v2, p[3] & 1u); break;
    case 0x28: if (v < 3u) { set.metro = (uint8_t)v; plat_store_save(OBJ_SETTINGS, &set, sizeof set); } break;
    case 0x29: eng_half(v & 1u); break;
    case 0x2B:                           /* a saved slot as it is: 0..127 patterns, then the Songs */
        if (n > 2u && slot_is(v2)) { dump.n = v2; dump.at = 0; dump.len = v2 < NUSER ? (user_ok(v2) ? sizeof(pat_t) : 0u) : (slot_ok(slot_at(v2), SONG_MAGIC, SONG_SZ) ? SONG_SZ : 0u); dump.on = 1; }
        break;
    case 0x2C:                           /* bytes for one, staged */
        for (i = 0; 3u + 2u * i + 1u < n; i++) if (v2 + i < 2044u) bulk[v2 + i] = (uint8_t)((p[3u + 2u * i] & 1u) << 7 | (p[4u + 2u * i] & 127u));
        break;
    case 0x2D:                           /* and into its place */
        if (n > 2u && slot_is(v2)) {
            uint8_t o[10];
            uint32_t k = ph_head(o, 6);
            o[k++] = (uint8_t)(v2 >> 7); o[k++] = (uint8_t)(v2 & 127u); o[k++] = slot_write(v2) ? 0u : 1u; o[k++] = 0xF7;
            plat_sysex_send(o, k);
            if (v2 == SONG_1 + sg.n && !sg.run) song_read(sg.n);
            app_say("RESTORED", v2 < NUSER ? "PATTERNS" : "SONGS");
        }
        break;
    case 0x2E:                           /* the Utility and MIDI setup */
        for (i = 0; n > 2u && i < sizeof PRM / sizeof PRM[0]; i++) if (PRM[i].kind == K_SET && PRM[i].at == v) {
            *set_at(v) = (uint8_t)clamp(p[2], PRM[i].lo, PRM[i].hi);
            plat_store_save(OBJ_SETTINGS, &set, sizeof set);
            ui.redraw = 1;
            break;
        }
        break;
    case 0x2A: transpose((int32_t)v - 64); break;
    default: break;
    }
    ui.redraw = 1;
}

/* controllers, as the manual lists them; the ones marked in NORM, the rest with KNOBS at ALL */
enum { CC_EL, CC_EL2, CC_PAT, CC_PART, CC_SCENE };
static const struct { uint8_t cc, kind, norm; uint16_t at; } CCS[] = {
    {3, CC_SCENE, 0, 0}, {5, CC_EL, 1, E_PORTA}, {7, CC_PART, 1, M_VOL}, {8, CC_EL, 0, E_KEYMODE}, {9, CC_PAT, 0, PO(uni)}, {10, CC_PART, 1, M_PAN}, {15, CC_EL, 0, E_LFO1_WAVE},
    {16, CC_EL2, 1, E_LFO1_SPD}, {18, CC_EL2, 1, E_PMD1}, {19, CC_EL, 1, E_FMD}, {22, CC_EL, 0, E_SYNC_PITCH}, {28, CC_EL, 0, E_FS}, {29, CC_EL, 0, E_FR}, {31, CC_EL, 0, E_AS},
    {34, CC_EL, 0, E_SYNC}, {35, CC_EL, 0, E_FM_DEPTH}, {39, CC_EL, 0, E_NOISE}, {48, CC_PAT, 1, PO(fx_param)}, {49, CC_EL, 1, E_DSW}, {50, CC_EL, 1, E_WAVE1}, {51, CC_EL, 1, E_WAVE2},
    {57, CC_EL2, 0, E_PMD2}, {59, CC_EL, 0, E_FTYPE}, {68, CC_PAT, 0, PO(balance)}, {71, CC_EL, 1, E_RESO}, {72, CC_EL, 1, E_AR}, {73, CC_EL, 1, E_AA}, {74, CC_EL, 1, E_CUTOFF}, {75, CC_EL, 1, E_AD},
    {80, CC_EL, 0, E_AMD}, {81, CC_EL2, 0, E_FEGD}, {82, CC_EL, 0, E_FA}, {83, CC_EL, 0, E_FD}, {88, CC_PAT, 0, PO(fx_type)}, {89, CC_PAT, 0, PO(fx_var)}, {94, CC_PART, 1, M_SEND}};
static void cc_in(uint32_t t, uint32_t c, uint32_t v)
{
    uint32_t i;
    if (c == 120u || c == 123u) { if (t == 0) eng_ctrl(64, 0); return; }
    if (t) {
        if (c == 71u) P.part[t][M_RES] = (uint8_t)v;
        else if (c == 74u) P.part[t][M_CUT] = (uint8_t)v;
    }
    for (i = 0; i < sizeof CCS / sizeof CCS[0]; i++) if (CCS[i].cc == c && (CCS[i].norm || set.ccio)) {
        if (CCS[i].kind == CC_PART) { P.part[t][CCS[i].at] = (uint8_t)v; return; }
        if (t) return;
        switch (CCS[i].kind) {
        case CC_EL: P.el[CCS[i].at] = (uint8_t)(c == 71u && v < 13u ? 13u : v); break;
        case CC_EL2: put2(P.el + CCS[i].at, c == 18u || c == 57u ? clamp((int32_t)v * 2, 1, 255) : (int32_t)(v * 2u + (v >> 6))); break;
        case CC_PAT: ((uint8_t *)&P)[CCS[i].at] = (uint8_t)v; break;
        default: cc_scene = (int32_t)v; return;
        }
        cc_sane = 1;
        return;
    }
    if (t == 0 && c < 96u) eng_ctrl(c, v);
}
static void cc_out(const prm_t *q, int32_t v)   /* a knob turned here, to whoever records it */
{
    uint32_t i, t = 0;
    if (ph_on()) return;
    for (i = 0; i < sizeof CCS / sizeof CCS[0]; i++) {
        int32_t x = v;
        if (!CCS[i].norm && !set.ccio) continue;
        if (CCS[i].kind == CC_PART) { if (q->kind != K_PART || (q->at & 7u) != CCS[i].at) continue; t = q->at >> 3; }
        else if (CCS[i].kind == CC_EL) { if (q->kind != K_EL || q->at != CCS[i].at) continue; }
        else if (CCS[i].kind == CC_EL2) { if (q->kind != K_EL2 || q->at != CCS[i].at) continue; x = v >> 1; }
        else if (CCS[i].kind == CC_PAT) { if (q->kind != K_PAT || q->at != CCS[i].at) continue; }
        else continue;
        if (set.ch[t] <= 16u) plat_midi_send(0x0Bu | (0xB0u | (set.ch[t] - 1u)) << 8 | (uint32_t)CCS[i].cc << 16 | (uint32_t)clamp(x, 0, 127) << 24, TO_USB);
        return;
    }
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
    uint32_t pkt, t;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = pkt >> 8 & 0xFFu, d1 = pkt >> 16 & 127u, d2 = pkt >> 24 & 127u, ch = st & 15u;
        if (st >= 0xF8u) { if (set.clk == 0u && (st == 0xF8u || set.mctl == 0u || set.mctl == 2u)) eng_clock(st, MIDI_T24); continue; }
        for (t = 0; t < 4u; t++) {       /* the tracks that listen to this channel */
            if (set.ch[t] != ch + 1u) continue;
            switch (st & 0xF0u) {
            case 0x90: eng_note(t, d1, d2); break;
            case 0x80: eng_note(t, d1, 0); break;
            case 0xB0: cc_in(t, d1, d2); break;
            case 0xC0: if (t == 0) pc_ask = (int32_t)d1; break;
            case 0xD0: if (t == 0) eng_ctrl(96, d1); break;
            case 0xE0: if (t == 0) eng_bend((int32_t)(d2 << 7 | d1) - 8192); break;
            default: break;
            }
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
    eng_usb = cap; eng_usb_gain = set.usb == 1u ? 0.5f : 1.0f; eng_dry = set.room;
    eng_voiced = !spk_quiet && (set.voice == 1u || (set.voice == 0u && plat_headphones() != 1));      /* the FM-1's own loudspeaker: spared what it cannot play */
    eng_render(lr, n, master_q12);
    eng_usb = 0;
    if ((EV.playing && !EV.lead) != was) {   /* told to whoever follows us */
        was = EV.playing && !EV.lead;
        if (set.mctl < 2u && !EV.clock_ext) plat_midi_send(0x0Fu | (was ? 0xFAu : 0xFCu) << 8, TO_USB);
    }
    {                                    /* the cable gets the sound even while the speaker rests */
        uint32_t i;
        if (spk_quiet) for (i = 0; i < 2u * n; i++) lr[i] = 0;
    }
    while (eng_mo_r != eng_mo_w) {       /* what the pattern plays, on the tracks' channels */
        uint32_t e = eng_mo[eng_mo_r & 31u], t = e >> 16 & 3u, c = set.ch[t];
        eng_mo_r++;
        if (set.notes || c > 16u || ph_on()) continue;
        plat_midi_send((e & 127u ? 0x09u : 0x08u) | ((e & 127u ? 0x90u : 0x80u) | (c - 1u)) << 8 | (e >> 8 & 127u) << 16 | (e & 127u) << 24, TO_USB);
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
static const char *const TAKES[] = {"VOICE", "ALL STEPS", "SYN STEP", "RHYTHM", "RHY 1", "RHY 2", "RHY 3", "CLEAR"};
static const uint8_t TAKEM[] = {T_VOICE, T_SYN | T_R1 | T_R2 | T_R3, T_SYN, T_R1 | T_R2 | T_R3, T_R1, T_R2, T_R3, T_CLR};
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
static void step_turn(uint32_t k, int32_t e, int all)   /* the step's note (or sound), velocity, length, pitch; or every step's */
{
    uint8_t *q = P.seq[cur_trk];
    uint32_t i = ui.step;
    int32_t v;
    if (all && k == 0 && !cur_trk) { steps_pitch(0, e); ui.kedit = 1; ui.rk = 0; ui.rk_t = plat_ms(); return; }   /* (a melody keeps its shape) */
    if (k == 0) {
        uint8_t was = q[Q_NOTE + i];
        q[Q_NOTE + i] = (uint8_t)clamp(was + e, 0, cur_trk ? 120 : 127);
        for (v = 0; v < 16; v++) if (v != (int32_t)i && !q[Q_MUTE + v] && q[Q_NOTE + v] == was) break;
        if (cur_trk && v == 16) for (v = 0; v < 16; v++) if (q[Q_MUTE + v] && q[Q_NOTE + v] == was) q[Q_NOTE + v] = q[Q_NOTE + i];   /* no other stroke has the old sound: the silent steps go along */
    }
    else if (k == 1u) q[Q_VEL + i] = (uint8_t)clamp(q[Q_VEL + i] + e * 3, 1, 127);
    else if (k == 2u) {
        v = (q[Q_GATEH + i] << 7 | q[Q_GATEL + i]) + e * ((q[Q_GATEH + i] << 7 | q[Q_GATEL + i]) > 128 ? 16 : 4);
        v = clamp(v, 0, 1023);
        q[Q_GATEL + i] = (uint8_t)(v & 127); q[Q_GATEH + i] = (uint8_t)(v >> 7);
    } else if (cur_trk) {
        v = q[Q_PITCH + i] > 63 ? q[Q_PITCH + i] - 128 : q[Q_PITCH + i];
        q[Q_PITCH + i] = (uint8_t)(clamp(v + e, -64, 24) & 127);
    }
    if (all) for (v = 0; v < 16; v++) {
        if (k == 2u) { q[Q_GATEL + v] = q[Q_GATEL + i]; q[Q_GATEH + v] = q[Q_GATEH + i]; }
        else { uint32_t a = k == 0 ? Q_NOTE : k == 1u ? Q_VEL : Q_PITCH; q[a + (uint32_t)v] = q[a + i]; }
    } else q[Q_MUTE + i] = 0;
    ui.kedit = 1; ui.dirty = 1; ui.redraw = 1; ui.rk = (uint8_t)k; ui.rk_t = plat_ms();
}
static int32_t sel_key(uint32_t k)       /* Pattern Select's place for a key: C2 .. B4, -1 outside */
{
    int32_t n = 53 + (int32_t)k + 12 * ui.oct - 48;
    return n < 0 || n > 35 ? -1 : n;
}
static void sel_event(uint32_t k, int down)   /* tapped: its pattern; held, PRESET gives it another */
{
    int32_t l = sel_key(k);
    if (down) { ui.khold = (uint8_t)(k + 1u); ui.kturn = 0; ui.redraw = 1; return; }
    if (ui.khold != k + 1u) return;
    ui.khold = 0; ui.redraw = 1;
    if (l >= 0 && !ui.kturn) psel(pnum(kmap.k[l]));
}
static void kmap_turn(int32_t e)
{
    int32_t l = sel_key(ui.khold - 1u), n;
    char t[8];
    if (l < 0) return;
    n = clamp(pnum(kmap.k[l]) + e, 0, (int32_t)NPAT - 1);
    kmap.k[l] = (uint8_t)pcode(n);
    ui.kturn = 1; kmap_t = plat_ms() | 1u;
    pat_name(n, t); app_say("THIS KEY", t);
}
static void view(uint32_t v)
{
    if (v == V_COPY) ui.from = ui.pat;
    ui.view = ui.view == v ? V_PAGE : (uint8_t)v;
    ui.seq = 0; ui.saving = 0; ui.redraw = 1;
}
static void song_turn(uint32_t k, int32_t e, int none)   /* a knob on the Song screen: the measure's settings; to the left of the first, none */
{
    static const uint8_t EVS[8] = {EV_PIT, EV_BPM, EV_SWG, EV_GAT, EV_BEAT, EV_DIR, EV_MUT, 255};
    static const int16_t LO[NEV] = {1, 200, 50, 1, 1, 1, 128}, HI[NEV] = {49, 3000, 83, 200, 3, 2, 143};
    uint32_t ev = EVS[ui.spage * 4u + k];
    int32_t v;
    eng_ov_t o;
    ui.rk = (uint8_t)k; ui.rk_t = plat_ms();
    if (ev == 255u) { v = clamp(sg.n + e, 0, NSONG - 1); if (v != sg.n && !sg.run) song_read((uint32_t)v); return; }
    if (sg.cur >= song_len()) { app_say("END", "PATTERN FIRST"); return; }
    v = ev_get(song[sg.cur], ev);
    if (none) v = 0;
    else if (!v) {                       /* from what is in force there */
        song_state(sg.cur, &o);
        if (e < 0) return;
        v = ev == EV_PIT ? o.pitch + 25 : ev == EV_BPM ? (o.on & 1u ? o.bpm10 : P.bpm10) : ev == EV_SWG ? (o.on & 8u ? o.swing : P.swing) : ev == EV_GAT ? (o.on & 2u ? o.gate : P.gate) :
            ev == EV_BEAT ? 1 : ev == EV_DIR ? 1 : 128 | (o.on & 32u ? o.mute : 0);
    } else {
        v += e * (ev == EV_BPM ? 10 : 1);
        if (v < LO[ev]) v = 0;
        if (v > HI[ev]) v = HI[ev];
    }
    ev_set(song[sg.cur], ev, v);
    song_edit();
}
static void copy_do(void)
{
    char t[12], u[24];
    uint32_t w = TAKEM[ui.take];
    if (w == T_CLR) { take(ui.pat, T_CLR | 2u << cur_trk); app_say("STEPS CLEARED", TRK[cur_trk]); return; }
    take(ui.from, w);
    pat_name(ui.from, t); u[0] = 0; cat(u, TAKES[ui.take]); cat(u, " OF");
    app_say(u, t);
}
static void song_cur(int32_t e)
{
    int32_t n = clamp(sg.cur + e, 0, clamp(song_len(), 0, NMEAS - 1));
    if (n == sg.cur) return;
    sg.cur = n;
    if (sg.run) { sg.jump = 1; song_again(); }
    ui.redraw = 1;
}
static void section(uint32_t s)
{
    if (ui.saving) { ui.saving = 0; ui.redraw = 1; return; }
    if (ui.view) { ui.view = V_PAGE; if (ui.sec == s) { ui.redraw = 1; return; } }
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
    case B_HOME:
        if (!shift) { ui.home = (uint8_t)(1u + ui.page[S_HOME]); section(S_HOME); break; }
        ui.km = ui.km == KM_KEY ? KM_PLAY : KM_KEY; ui.seq = 0;
        transpose(0);
        app_say("KEYS", ui.km ? "TRANSPOSE" : "PLAY");
        break;
    case B_FX: if (shift) { eng_half(0); app_say("NEXT BAR", "HALF TIME"); } else section(S_FX); break;
    case B_ENV: if (shift) { eng_half(1); app_say("NEXT BAR", "DOUBLE TIME"); } else section(S_ENV); break;
    case B_LFO: if (shift) { P.reverse ^= 1u; ui.dirty = 1; app_say("PLAY", P.reverse ? "REVERSE" : "FORWARD"); } else section(S_LFO); break;
    case B_EDIT: if (shift) view(V_COPY); else if (ui.view == V_COPY) copy_do(); else section(S_EDIT); break;
    case B_GLO: if (shift) tap_tempo(); else section(S_GLO); break;
    case B_ARP: if (shift) view(V_SONG); else if (ui.view == V_SONG) { ui.spage ^= 1u; ui.redraw = 1; } else section(S_FREE); break;
    case B_SEQ:
        ui.saving = 0; ui.khold = 0;
        if (shift) { ui.km = ui.km == KM_SEL ? KM_PLAY : KM_SEL; ui.seq = 0; app_say("KEYS", ui.km ? "PATTERN SELECT" : "PLAY"); }
        else if (ui.km) { if (ui.km == KM_KEY) transpose(0); ui.km = KM_PLAY; app_say("KEYS", "PLAY"); }
        else { ui.seq ^= 1u; ui.view = V_PAGE; app_say(ui.seq ? "STEPS" : "KEYS", TRK[cur_trk]); }
        break;
    case B_PLAY:
        if (ui.view == V_SONG && (shift || !EV.playing)) song_play(shift ? 0 : sg.cur);
        else if (shift && EV.playing) { ui.rolling = 1; eng_roll_n = roll_len(set.roll); app_say("ROLL", set.roll == 0 ? "LO" : set.roll == 1u ? "MID" : "HI"); }   /* Retrigger & Roll, while held */
        else eng_play(!EV.playing);
        break;
    case B_REC:
        if (ui.view == V_SONG) { sg.loop ^= 1u; sg.jump = 0; if (sg.run) sg.cur = sg.at; song_again(); app_say("MEASURE", sg.loop ? "LOOP" : "GOES ON"); return; }
        if (shift && EV.playing && !eng_feg_rec) { eng_top(); app_say("TOP", ""); return; }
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
        } else if (shift && ui.view == V_SONG) { song_shift(sg.cur, k == B_OCTUP); app_say("MEASURE", k == B_OCTUP ? "INSERTED" : "DELETED"); }
        else if (shift) { scene_apply(&P, k == B_OCTUP ? 127 : 0); app_say("SCENE", k == B_OCTUP ? "2" : "1"); }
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
    if (ui.view == V_SONG) {
        t[0] = 0; cat(t, "SONG "); itoa_(sg.n + 1, t + 5);
        app_say(t, song_save() ? set.protect ? "PROTECTED" : "NOT SAVED" : "SAVED");
        return;
    }
    if (!ui.saving) {
        ui.saving = 1; ui.view = V_PAGE;
        ui.name_at = 0;
        if (ui.pat >= (int32_t)NFACT) ui.slot = ui.pat - (int32_t)NFACT;
        else { ui.slot = 0; while (ui.slot < (int32_t)NUSER - 1 && user_ok((uint32_t)ui.slot)) ui.slot++; }
    } else {
        int32_t n = ui.slot + (int32_t)NFACT;
        ui.saving = 0;
        pat_name(n, t);
        if (pat_save((uint32_t)ui.slot) == 0) { ui.pat = ui.want = n; ui.dirty = 0; orig = P; app_say("SAVED", t); }
        else app_say("SAVE", set.protect ? "PROTECTED" : "FAILED");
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
        if (ui.km == KM_KEY) {           /* Transpose: C3 is the pattern as it is */
            transpose(53 + (int32_t)k + 12 * ui.oct - 60);
            sgn(trans, t); app_say("TRANSPOSE", t);
            return;
        }
        v = set.vel ? set.vel : touch_vel(k);
        if (!v) v = 1;
        ui.knote[k] = (uint8_t)n; ui.kon[k] = (uint8_t)(cur_trk + 1u);
        eng_note(cur_trk, (uint32_t)n, v);
        if (set.ch[cur_trk] <= 16u) plat_midi_send(0x09u | (0x90u | (set.ch[cur_trk] - 1u)) << 8 | (uint32_t)n << 16 | v << 24, TO_USB);
        if (cur_trk) { inst_name((uint32_t)n, t); app_say(TRK[cur_trk], t); }
    } else if (ui.kon[k]) {
        eng_note(ui.kon[k] - 1u, ui.knote[k], 0);
        if (set.ch[ui.kon[k] - 1u] <= 16u) plat_midi_send(0x08u | (0x80u | (set.ch[ui.kon[k] - 1u] - 1u)) << 8 | (uint32_t)ui.knote[k] << 16, TO_USB);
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
        if (i >= 8u) eng_roll_n = down ? roll_len(i - 8u) : 0;   /* the last three: a roll of 1, 2, 4 steps */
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
    if (ui.km == KM_SEL) {               /* the keys whose pattern plays, and the one that comes */
        for (i = 0; i < NKEYS; i++) {
            int32_t l = sel_key(i), n = l < 0 ? -1 : pnum(kmap.k[l]);
            if (l < 0) continue;
            if (n == ui.pat || ui.khold == i + 1u) k |= 1u << i; else if (n == ui.want && ui.want != ui.pat) { if (plat_ms() >> 7 & 1u) k |= 1u << i; } else dk |= 1u << i;
        }
        b |= 1u << B_SEQ;
    } else if (ui.km == KM_KEY) {
        for (i = 0; i < NKEYS; i++) if (53 + (int32_t)i + 12 * ui.oct - 60 == trans) k |= 1u << i;
        b |= 1u << B_HOME;
    } else if (ui.seq) {
        for (i = 0; i < 16u; i++) {
            uint32_t bit = 1u << WK[i];
            int s = !P.seq[cur_trk][Q_MUTE + i] && i < P.beat;
            if (EV.playing && EV.step == i) s = !s;
            if (s) k |= bit; else if (i < P.beat) dk |= bit;
        }
        k |= 1u << BK[cur_trk];
        for (i = 0; i < 4u; i++) if (!(P.mute >> i & 1u)) dk |= 1u << BK[4u + i];
        if (eng_roll_n) k |= 1u << BK[eng_roll_n == 4u ? 10 : eng_roll_n > 1u ? 9 : 8];
        b |= 1u << B_SEQ;
    } else for (i = 0; i < NKEYS; i++) if (ui.kon[i]) k |= 1u << i;
    if (!ui.seq) b |= 1u << (ui.view == V_SONG ? B_ARP : ui.view == V_COPY ? B_EDIT : SB[ui.sec]);
    if (ui.view == V_SONG ? sg.dirty : ui.dirty || ui.saving) b |= 1u << B_SAVE;
    if (ui.view == V_SONG ? sg.loop : eng_rec_on || eng_feg_rec) b |= 1u << B_REC;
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
        else if (ui.km == KM_SEL) sel_event(k, down);
        else if (ui.seq) seq_key(k, down);
        else if (down) key_play(k, 1);
    }
    ui.keys = keys;
    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if ((btn & bit) && !(ui.btn & bit)) { if (k == B_SAVE) ui.shift_used = 0; else if (k != B_SEL) press(k, (int)sh); }
        if (!(btn & bit) && (ui.btn & bit) && k == B_HOME) ui.home = 0;
        if (!(btn & bit) && (ui.btn & bit) && k == B_PLAY && ui.rolling) { ui.rolling = 0; eng_roll_n = 0; }
        if (!(btn & bit) && (ui.btn & bit) && k == B_SAVE) { if (ui.shift_used != 2u) save_release(); ui.shift_used = 0; }
    }
    if (btn != ui.btn) ui.redraw = 1;
    ui.btn = btn;
    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (ui.saving) ui.slot = clamp(ui.slot + e, 0, NUSER - 1);
        else if (ui.rolling) { set.roll = (uint8_t)clamp(set.roll + (e > 0 ? 1 : -1), 0, 2); eng_roll_n = roll_len(set.roll); app_say("ROLL", set.roll == 0 ? "LO" : set.roll == 1u ? "MID" : "HI"); plat_store_save(OBJ_SETTINGS, &set, sizeof set); }
        else if (ui.home) { ui.page[S_HOME] = (uint8_t)(ui.home - 1u); voice_turn(e); }
        else if (ui.km == KM_SEL && ui.khold) kmap_turn(e * (sh ? 16 : 1));
        else if (ui.view == V_COPY) ui.from = clamp(ui.from + e * (sh ? 16 : 1), 0, (int32_t)NPAT - 1);
        else if (ui.view == V_SONG) {    /* End, ----, the patterns */
            uint32_t c = song[sg.cur][W_PAT];
            int32_t n = clamp((c == C_END ? -2 : pnum(c)) + e * (sh ? 16 : 1), -2, (int32_t)NPAT - 1);
            song_pat(sg.cur, n == -2 ? C_END : n < 0 ? 0u : pcode(n));
        } else pat_go(clamp((psq_n ? ui.pat : ui.want) + e * (sh ? 16 : 1), 0, (int32_t)NPAT - 1));
        ui.redraw = 1;
    }
    if ((e = plat_enc(EN_ALGO)) != 0) {  /* the Scene knob */
        int32_t x = clamp(P.scene + e * (sh ? 1 : 5), 0, 127);
        if (x != P.scene) { uint32_t f = plat_lock(); scene_apply(&P, (uint32_t)x); plat_unlock(f); }
        ui.redraw = 1;
    }
    if ((e = plat_enc(EN_SELECT)) != 0) {
        if (ui.view == V_SONG) song_cur(e * (sh ? 10 : 1));
        else if (ui.view == V_COPY || (ui.seq && !sh)) track((uint32_t)((cur_trk + 4 + (e > 0 ? 1 : -1)) & 3));
        else if (ui.seq) { steps_move(cur_trk, e > 0 ? 1 : -1); app_say("STEPS", e > 0 ? "LATER" : "EARLIER"); }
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
        } else if (ui.view == V_SONG) song_turn(k, e, (int)sh && e < 0);
        else if (ui.view == V_COPY) {
            if (k == 0) ui.from = clamp(ui.from + e * (sh ? 16 : 1), 0, (int32_t)NPAT - 1);
            else if (k == 1u) ui.take = (uint8_t)clamp(ui.take + (e > 0 ? 1 : -1), 0, (int32_t)sizeof TAKEM - 1);
            else if (k == 2u) { steps_move(cur_trk, e > 0 ? 1 : -1); app_say("STEPS", e > 0 ? "LATER" : "EARLIER"); }
            else { steps_pitch(cur_trk, e); app_say("STEPS", e > 0 ? "HIGHER" : "LOWER"); }
            ui.rk = (uint8_t)k; ui.rk_t = plat_ms(); ui.redraw = 1;
        } else if (ui.seq) step_turn(k, e, (int)sh);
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
            cv_mix(cx + x, cy + y, KNOB[(y + 15) * 31 + x + 15], 1.0f);
            t = (float)x * sx_ - (float)y * cx_;          /* along the pointer, and across */
            if (t > 2.0f && t < 11.5f) cv_mix(cx + x, cy + y, touched ? COL_REC : COL_HI, fm_clampf(t - 2.0f, 0.0f, 1.0f) * fm_clampf(11.0f - t, 0.0f, 1.0f) * fm_clampf(2.15f - 0.06f * t - fm_fabsf((float)x * cx_ + (float)y * sx_), 0.0f, 1.0f));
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
    else if (EV.lead) { t[0] = '-'; itoa_(EV.lead, t + 1); }
    else if (ui.view == V_SONG) { uint32_t c = song[sg.cur][W_PAT]; if (c == C_END) { t[0] = 0; cat(t, "END "); } else if (!c) { t[0] = 0; cat(t, "----"); } else pat_name(pnum(c), t); }
    else if (ui.view == V_COPY) pat_name(ui.from, t);
    else if (led_on()) {                 /* a parameter's value */
        int32_t v = prm_get(&P, led.q);
        prm_text(led.q, v, t);
        for (i = 0; t[i]; i++) if (!((t[i] >= '0' && t[i] <= '9') || t[i] == '-' || t[i] == '+' || t[i] == '.' || t[i] == '%')) break;
        if (t[i]) itoa_(v - led.q->lo, t);
        else { for (i = 0; t[i]; i++) if (t[i] == '+' || t[i] == '%') t[i] = ' '; if (i && t[i - 1u] == ' ') t[i - 1u] = 0; }
    } else pat_name(sg.run ? ui.pat : ui.want, t);
    led_text(4, 4, t);
    if (ui.msg_until && plat_ms() < ui.msg_until) {
        cv_text(94, 3, &FONT_XS, ui.msg[0], COL_OR);
        cv_text(94, 18, &FONT_B, ui.msg[1], COL_HI);
        return;
    }
    if (ui.view == V_SONG) {
        t[0] = 0; cat(t, "SONG "); itoa_(sg.n + 1, t + 5); if (sg.dirty) cat(t, "*");
        cv_text(94, 3, &FONT_XS, t, COL_OR);
        t[0] = 0; cat(t, "BAR "); itoa_(sg.cur + 1, t + 4); cat(t, "/"); itoa_(song_len(), b); cat(t, b);
        cv_text(94, 18, &FONT_B, t, sg.run && sg.cur != sg.at ? COL_TX : COL_HI);
        cv_rect(228, 6, 7, 5, EV.playing && (EV.step & 3u) < 2u ? COL_REC : COL_OFF);
        return;
    }
    if (ui.view == V_COPY) {
        cv_text(94, 3, &FONT_XS, "COPY FROM", COL_OR);
        pat_read(ui.from, &tmpp);
        for (i = 0; i < 10u; i++) t[i] = tmpp.name[i] < 32 ? ' ' : tmpp.name[i];
        t[10] = 0;
        cv_text(94, 18, &FONT_B, t, COL_HI);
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
    if (spk_quiet) x = cv_text(x + 8, 22, &FONT_XS, "USB", COL_TX);
    if (ui.voice >= 0) { b[0] = 0; pat_name(ui.voice, b); cv_text(x + 8, 22, &FONT_XS, b, COL_OR); }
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
static void draw_song(int32_t y0)        /* sixteen measures and what is in them */
{
    int32_t i, a = sg.cur & ~15, n = song_len();
    char t[8];
    cv_rect(0, y0 - 2, 240, 39, COL_PAN);
    for (i = 0; i < 16 && a + i < NMEAS; i++) {
        int32_t x = 1 + i * 15, k = a + i, p = pnum(song[k][W_PAT]);
        const uint8_t *m = song[k];
        uint16_t c = k >= n ? COL_BG : p >= 0 ? COL_OR : RGB(132, 98, 44);
        cv_rect(x, y0 + 3, 13, 20, c);
        if (k == n) { cv_rect(x, y0 + 3, 3, 20, COL_REC); continue; }
        if (k < n && p >= 0) { itoa_(p < (int32_t)NFACT ? p + 1 : p - (int32_t)NFACT + 1, t); if (p < 99) txt_c(x + 7, y0 + 6, &FONT_XS, t, COL_INK); }
        if (k < n && (m[W_PIT] | m[W_BPL] | m[W_BPH] | m[W_SWG] | m[W_GAT] | m[W_MUT])) cv_rect(x + 5, y0 + 25, 3, 3, COL_TX);
        if (sg.run && k == sg.at) cv_rect(x, y0, 13, 2, COL_REC);
        if (k == sg.cur) cv_rect(x, y0 + 30, 13, 3, COL_HI);
    }
    if (sg.cur == n) cv_rect(1 + (sg.cur & 15) * 15, y0 + 30, 13, 3, COL_HI);
}
static void draw_top(void)
{
    const page_t *pg = &PAGES[page_now()];
    uint32_t i, n = SEC_AT[ui.sec + 1u] - SEC_AT[ui.sec];
    char t[24];
    cv_begin(240, 96, COL_BG);
    draw_head();
    cv_rect(0, 42, 240, 15, COL_OR);     /* the section */
    if (ui.view == V_SONG) draw_song(59); else draw_graph(ui.seq || ui.saving || ui.view ? G_SCOPE : pg->g, 59, 35);
    if (ui.view == V_SONG) cv_text(6, 42, &FONT_XS, sg.loop ? "THIS BAR AGAIN AND AGAIN" : ui.spage ? "MEASURE, SONG   PRESET: PATTERN" : "MEASURE   PRESET: PATTERN", COL_INK);
    else if (ui.view == V_COPY) { t[0] = 0; cat(t, "EDIT: COPY   K3 K4: "); cat(t, cur_trk ? "R" : "SYN"); if (cur_trk) { char u[4]; itoa_(cur_trk, u); cat(t, u); } cv_text(6, 42, &FONT_XS, t, COL_INK); }
    else if (ui.saving) cv_text(6, 42, &FONT_XS, "SAVE TO: PRESET   NAME: K1 K2", COL_INK);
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
        if (ui.view == V_SONG) {
            static const char *const N[8] = {"PITCH", "BPM", "SWING", "GATE", "BEAT", "WAY", "MUTE", "SONG"};
            static const uint8_t EVS[8] = {EV_PIT, EV_BPM, EV_SWG, EV_GAT, EV_BEAT, EV_DIR, EV_MUT, 255};
            uint32_t j = ui.spage * 4u + k, ev = EVS[j];
            float a;
            char u[8];
            v = ev == 255u ? sg.n + 1 : ev_get(song[sg.cur], ev);
            t[0] = 0;
            if (!v) cat(t, "----");
            else if (ev == EV_PIT) sgn(v - 25, t);
            else if (ev == EV_BPM) { itoa_(v / 10, t); cat(t, "."); itoa_(v % 10, u); cat(t, u); }
            else if (ev == EV_BEAT) cat(t, v == 1 ? "16" : v == 2 ? "12" : "8");
            else if (ev == EV_DIR) cat(t, v == 2 ? "REV" : "FWD");
            else if (ev == EV_MUT) { u[0] = v & 1 ? '-' : 'S'; u[1] = v & 2 ? '-' : '1'; u[2] = v & 4 ? '-' : '2'; u[3] = v & 8 ? '-' : '3'; u[4] = 0; cat(t, u); }
            else { itoa_(v, t); if (ev != 255u) cat(t, "%"); }
            a = !v ? 0.0f : ev == EV_PIT ? (float)(v - 1) / 48.0f : ev == EV_BPM ? (float)(v - 200) / 2800.0f : ev == EV_SWG ? (float)(v - 50) / 33.0f : ev == EV_GAT ? (float)v / 200.0f :
                ev == EV_BEAT ? (float)(3 - v) * 0.5f : ev == EV_DIR ? (float)(v - 1) : ev == EV_MUT ? (float)(v & 15) / 15.0f : (float)sg.n / 9.0f;
            txt_c(cx, 1, &FONT_XS, N[j], now_ ? COL_REC : COL_INK);
            knob(cx, 37, a, -1.0f, ev == EV_PIT && v, now_);
            txt_c(cx, 57, text_w(&FONT_B, t) > 58 ? &FONT_XS : &FONT_B, t, v ? COL_INK : COL_GRY);
            continue;
        }
        if (ui.view == V_COPY) {
            static const char *const N[4] = {"FROM", "WHAT", "MOVE", "PITCH"};
            t[0] = 0;
            if (k == 0) pat_name(ui.from, t); else if (k == 1u) cat(t, TAKES[ui.take]); else cat(t, "- +");
            txt_c(cx, 1, &FONT_XS, N[k], now_ ? COL_REC : COL_INK);
            knob(cx, 37, k == 0 ? (float)ui.from / (float)(NPAT - 1u) : k == 1u ? (float)ui.take / (float)(sizeof TAKEM - 1u) : 0.5f, -1.0f, k > 1u, now_);
            txt_c(cx, 57, text_w(&FONT_B, t) > 58 ? &FONT_XS : &FONT_B, t, COL_INK);
            continue;
        }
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
    if (ui.km) {                         /* what the keys do now */
        char u[40];
        uint32_t k;
        cv_rect(0, 3, 240, 20, COL_BG);
        if (ui.km == KM_KEY) { u[0] = 0; cat(u, "TRANSPOSE  "); sgn(trans, b); cat(u, b); cv_text(6, 5, &FONT_XS, u, COL_HI); }
        else {
            int32_t x = cv_text(6, 5, &FONT_XS, "SELECT  ", COL_OR);
            pat_name(ui.pat, b); x = cv_text(x, 5, &FONT_XS, b, COL_HI) + 8;
            if (eng_next_ready && EV.playing) { pat_name(ui.want, b); x = cv_text(x, 5, &FONT_XS, b, COL_OR) + 6; }
            for (k = 0; k < psq_n && x < 205; k++) { pat_name(psq[k], b); x = cv_text(x, 5, &FONT_XS, b, COL_TX) + 6; }
            if (k < psq_n) cv_text(x, 5, &FONT_XS, "..", COL_TX);
        }
    } else for (t = 0; t < 4u; t++) {    /* the tracks: black buttons, the one in hand with its LED */
        int32_t x = 4 + (int32_t)t * 38;
        int m = P.mute >> t & 1u;
        cv_rect(x, 5, 35, 17, COL_BLK);
        cv_rect(x + 9, 5, 17, 3, t == cur_trk ? COL_REC : COL_OFF);
        b[0] = t ? 'R' : 'S'; b[1] = t ? (char)('0' + t) : 'Y'; b[2] = t ? 0 : 'N'; b[3] = 0;
        if (m) { b[0] = 'M'; b[1] = t ? (char)('0' + t) : 'S'; b[2] = 0; }
        txt_c(x + 17, 7, &FONT_XS, b, m ? COL_GRY : COL_HI);
    }
    if (!ui.km) {
    cv_text(160, 5, &FONT_XS, "S1", P.scene == 0 ? COL_REC : COL_INK);
    cv_rect(177, 12, 42, 3, COL_SH);
    cv_rect(177, 12, 1 + (int32_t)P.scene * 40 / 127, 3, COL_OR);
    cv_rect(176 + (int32_t)P.scene * 38 / 127, 7, 6, 13, COL_BLK);
    cv_text(223, 5, &FONT_XS, "S2", P.scene == 127 ? COL_REC : COL_INK);
    }
    cv_rect(2, 25, 236, 35, COL_BLK);    /* the steps in a black window: lit as high as they are hard, the one that sounds nearly white */
    for (i = 0; i < 16u; i++) {
        const uint8_t *q = P.seq[cur_trk];
        int32_t x = 4 + (int32_t)i * 14 + (int32_t)(i >> 2) * 3, h = 4 + q[Q_VEL + i] * 27 / 127;
        int on = !q[Q_MUTE + i] && q[Q_VEL + i], here = EV.playing && EV.step == i;
        if (i >= P.beat) continue;
        cv_rect(x, 27, 12, 31, on ? RGB(92, 18, 20) : here ? RGB(74, 86, 98) : RGB(30, 36, 43));
        if (on) cv_rect(x, 58 - h, 12, h, here ? RGB(255, 206, 196) : COL_REC);
        if (!(i & 3u)) cv_rect(x, 62, 53 - (P.beat < i + 4u ? (int32_t)(i + 4u - P.beat) * 14 : 0), 2, COL_INK);   /* a line under each beat */
        if (ui.seq && ui.step == i) cv_rect(x, 61, 12, 5, COL_OR);
    }
    cv_blit(0, 172);
}
#include "intro.h"
void app_ui_init(void)
{
    touch_on(1);
    plat_usb_audio_full(1);
    intro_t0 = plat_ms();
    intro_on = 1;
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
    if (intro_on) ui.redraw = 0;
    input();
    if (intro_on && (ui.redraw || ui.keys || now - intro_t0 >= INTRO_MS)) { intro_on = 0; ui.redraw = 1; }
    { uint32_t k; for (k = 0; k < 24u && sysex_take(); k++) sysex_do(); }
    speaker();
    phone_tick(now);
    if (cc_scene >= 0) { uint32_t f = plat_lock(); scene_apply(&P, (uint32_t)cc_scene); plat_unlock(f); cc_scene = -1; ui.redraw = 1; }
    if (cc_sane) { cc_sane = 0; pat_sane(&P); ui.dirty = 1; ui.redraw = 1; }
    eng_lead = set.metro == 2u ? 0u : (uint8_t)(set.metro + 1u);
    if (pc_ask >= 0) { pat_go(clamp(pc_ask, 0, (int32_t)NPAT - 1)); pc_ask = -1; }
    if (eng_loaded != ui.loaded) { ui.loaded = eng_loaded; pat_came(eng_fresh); }   /* the pattern asked for has come in */
    song_tick();
    if (kmap_t && now - kmap_t > 1500u) { kmap_t = 0; plat_store_save(OBJ_PANEL, &kmap, sizeof kmap); }
    if (ann_on() && ann_where()) { char t[40]; pat_name(ui.pat, t); cat(t, " "); cat(t, PAGES[SEC_AT[ui.sec] + ui.page[ui.sec]].nm); ann_say(t, 0, ANN_NOW); }
    ann_tick(now);
    if (ui.msg_until && now >= ui.msg_until) { ui.msg_until = 0; ui.redraw = 1; }
    if (ui.rk_t && now - ui.rk_t > 700u) { ui.rk_t = 0; ui.redraw = 1; }
    if (led.q && now - led.t >= 1500u) { led.q = 0; ui.redraw = 1; }
    { static uint8_t lead; if (EV.lead != lead) { lead = EV.lead; ui.redraw = 1; } }
    if (EV.bpm10 != last_bpm) { last_bpm = EV.bpm10; ui.redraw = 1; }
    if (intro_on) { draw_intro((int32_t)(now - intro_t0)); return; }
    if (ui.redraw) { ui.redraw = 0; draw_top(); draw_params(); draw_seq(); last_scope = now; last_step = EV.step | (uint32_t)EV.playing << 8; }
    else if ((EV.step | (uint32_t)EV.playing << 8) != last_step) { last_step = EV.step | (uint32_t)EV.playing << 8; draw_seq(); }
    else if (now - last_scope >= 50u && (EV.vmask || EV.playing || eng_feg_rec)) { last_scope = now; draw_top(); }
}
void app_init(void)
{
    {
        int got = plat_store_load(OBJ_SETTINGS, &set, sizeof set);
        uint32_t i;
        if (got < 12 || set.magic != 0x35415053u) { for (i = 0; i < sizeof set; i++) ((uint8_t *)&set)[i] = 0; set.magic = 0x35415053u; set.sync_out = 1; }
        else for (i = (uint32_t)got; i < sizeof set; i++) ((uint8_t *)&set)[i] = 0;   /* an earlier version's, shorter */
        for (i = 0; i < 4u; i++) if (!set.ch[i] || set.ch[i] > 17u) set.ch[i] = (uint8_t)(i + 1u);
        if (set.metro > 2u) set.metro = 0;
        if (set.roll > 2u) set.roll = 0;
        if (set.usb > 1u) set.usb = 0;
    }
    eng_init();
    if (plat_cpu2_set(1) == 0) { eng_cpu2_run = cpu2_go; eng_cpu2_wait = plat_cpu2_wait; }
    pat_read(0, &P);
    orig = P;
    ui.pat = ui.want = 0; ui.voice = -1;
    if (plat_store_load(OBJ_PANEL, &kmap, sizeof kmap) != (int)sizeof kmap || kmap.magic != 0x59454B35u) {
        uint32_t i;
        kmap.magic = 0x59454B35u;        /* the FM-1's lowest key: P.01, and on from there */
        for (i = 0; i < 36u; i++) kmap.k[i] = (uint8_t)pcode((int32_t)((i + 31u) % 36u));
    }
    song_read(0);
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
    else if (!strcmp(what, "song")) *got = sg.run;
    else if (!strcmp(what, "meas")) *got = sg.at;
    else if (!strcmp(what, "cur")) *got = sg.cur;
    else if (!strcmp(what, "queue")) *got = (int)psq_n;
    else if (!strcmp(what, "voice")) *got = ui.voice;
    else if (!strcmp(what, "roll")) *got = eng_roll_n;
    else if (!strcmp(what, "pitch")) *got = eng_pitch;
    else if (!strcmp(what, "lead")) *got = EV.lead;
    else if (!strcmp(what, "mute")) *got = P.mute;
    else if (!strcmp(what, "len")) *got = song_len();
    else if (!strncmp(what, "syn", 3)) *got = P.seq[0][atoi(what + 3)];
    else if (!strncmp(what, "rhy", 3)) *got = P.seq[1][atoi(what + 3)];
    else return 0;
    return 1;
}
#endif
