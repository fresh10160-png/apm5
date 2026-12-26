/* SPDX-License-Identifier: MPL-2.0 */
/* APM-5: a five-voice analog-modelling synth with a 4 x 16 pattern sequencer, two Scenes and a four-track Free EG.
 * A pattern is kept in the parameter layout Yamaha published for the AN200 (Owner's Manual, MIDI Data Format), so a
 * SysEx parameter change or bulk dump lands at the same address and means the same thing. The DSP is our own. */
#pragma once
#include <stdint.h>

#define SR 44100.0f
#define CT 32u                           /* a control tick: 32 frames, 0.73 ms */
#define NV 5                             /* voices */

/* element addresses (table <1-3>); two-byte values are MSB (1 bit), LSB (7 bits) */
enum {
    E_KEYMODE = 0x00, E_PBUP, E_PBDN, E_PEG_DEC, E_PEG_DEPTH, E_PEG_SW, E_PORTA_MODE, E_PORTA, E_LFO_RESET, E_LFO1_WAVE,
    E_LFO1_SPD = 0x0A, E_LFO1_DELAY = 0x0C, E_LFO2_SPD = 0x0D, E_SYNC = 0x0F, E_SYNC_PITCH, E_SYNC_DEPTH, E_SYNC_SRC,
    E_SYNC_SW, E_FM_DEPTH, E_FM_SRC1, E_FM_SRC2, E_WAVE1, E_COARSE1, E_FINE1, E_EDGE1, E_PW1, E_PWMD1, E_PWMS1,
    E_PMD1 = 0x1E, E_WAVE2 = 0x20, E_COARSE2, E_FINE2, E_EDGE2, E_PW2, E_PWMD2, E_PWMS2, E_PMD2 = 0x27,
    E_LVL1 = 0x29, E_LVL2, E_RING, E_NOISE, E_FA, E_FD, E_FS, E_FR, E_HPF, E_FTYPE, E_CUTOFF, E_RESO, E_FEGD = 0x35,
    E_FVEL = 0x37, E_KTRK, E_FMD, E_AA, E_AD, E_AS, E_AR, E_FEEDBACK, E_VOLUME, E_AVEL, E_AMD, E_DWET, E_DSW,
    E_MTX = 0x44, E_OCT = 0x75, E_PEG_ATK, E_LFO2_WAVE, E_LFO_ASSIGN, E_FM_ALGO, E_SIZE = 0x7A
};
/* scene addresses (table <1-5>) */
enum { S_LFO1 = 0, S_AA = 2, S_AD, S_AS, S_AR, S_FA, S_FD, S_FS, S_FR, S_PORTA, S_SYNCP, S_FMD, S_NOISE, S_FTYPE, S_CUT,
       S_RES, S_FEGD, S_BAL = 0x13, S_VOL, S_PAN, S_SEND, S_FXP, S_SIZE };
/* step sequence addresses (tables <1-7> and <2-8>) */
enum { Q_UNIT = 0, Q_LEN = 1, Q_NOTE = 0x06, Q_VEL = 0x16, Q_GATEL = 0x26, Q_PITCH = 0x36, Q_GATEH = 0x46, Q_MUTE = 0x56,
       Q_SIZE = 0x66 };
/* a track's part (table <2-6>) */
enum { M_VOL, M_PAN, M_SEND, M_CUT, M_RES, M_SIZE };

#define PAT_MAGIC 0x35504D41u            /* "AMP5" */
#define FEG_N 192
typedef struct {
    uint32_t magic;
    char name[10];
    uint8_t cat, uni, uni_det;           /* voice common: unison, detune 1..32 */
    uint8_t beat, swing, reverse;        /* 16 / 12 / 8, 50..83, 0 / 1 */
    uint16_t bpm10, gate;                /* 200..3000, 1..200 % */
    uint8_t gain, drive, amp, dlpf, dlevel, eq[7];   /* the voice's distortion and 3-band EQ */
    uint8_t feg_trig, feg_loop, feg_len, feg_prm[4], feg_on[4];
    uint8_t scene, balance;              /* AN200 additional: scene control, VCO1/2 balance */
    uint8_t fx_type, fx_var, fx_param;   /* effect: MSB, LSB, parameter */
    uint8_t mute;                        /* bit t: track t muted */
    uint8_t part[4][M_SIZE];             /* 0 the synth, 1..3 the rhythm tracks */
    uint8_t el[E_SIZE];
    uint8_t sc[2][S_SIZE];
    uint8_t seq[4][Q_SIZE];
    uint8_t feg[4][FEG_N];
} pat_t;

static inline int32_t get2(const uint8_t *p) { return (p[0] & 1) << 7 | (p[1] & 127); }
static inline void put2(uint8_t *p, int32_t v) { p[0] = (uint8_t)(v >> 7 & 1); p[1] = (uint8_t)(v & 127); }

extern pat_t P;                          /* the pattern being played and edited */
extern pat_t P_next;                     /* the one that follows at the bar's end */
extern volatile uint8_t eng_next_ready;  /* 1: P_next is whole; the render takes it at the bar's end and clears this. 2: the same pattern
                                          * again (as it is, edits and all), 3: stop there, 4: P_next now, and start */
typedef struct { uint16_t bpm10, gate; uint8_t beat, swing, reverse, mute, on; int8_t pitch; } eng_ov_t;
extern eng_ov_t eng_ov;                  /* taken with the pattern: what on's bits (tempo, gate, beat, swing, way, mutes, pitch) set over it */
extern volatile int8_t eng_pitch;        /* the synth track played this much higher */
extern volatile uint8_t eng_lead;        /* bars of clicks before a recording started from a standstill */
extern volatile uint32_t eng_loaded;     /* counts the patterns taken */
extern volatile uint8_t eng_fresh;       /* the last one came from P_next (or was the same going on) */

typedef struct {                         /* what the screen shows */
    volatile uint8_t playing, step, rec, clock_ext, roll, lead;   /* lead: beats still to be counted in */
    volatile uint32_t bar;
    volatile uint8_t vmask;              /* voices sounding */
    volatile uint32_t bpm10;             /* now, the clock's when it follows one */
} eng_view_t;
extern eng_view_t EV;

void eng_init(void);
void pat_default(pat_t *p);
void eng_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void eng_panic(void);
/* events: from the main loop or the render (a short queue, taken at the next control tick) */
void eng_note(uint32_t track, uint32_t note, uint32_t vel);   /* vel 0: off */
void eng_play(int on);
void eng_top(void);                      /* back to the pattern's first step, now */
void eng_half(int dbl);                  /* the next bar at half the speed (its first half), or at double (twice through) */
void eng_clock(uint32_t status, uint32_t t24);   /* MIDI F8 / FA / FB / FC, and when, on a 24 MHz clock */
void eng_ctrl(uint32_t cc, uint32_t val);   /* a controller, for the matrix (1..95; 96 after touch) */
void eng_bend(int32_t v);                /* -8192..8191 */
void scene_apply(pat_t *p, uint32_t x);  /* 0..127: the scenes' mix written to the voice */
void scene_store(pat_t *p, uint32_t s);
int32_t feg_param_get(const pat_t *p, uint32_t id);   /* Free EG parameter id -> 0..255, -1 none */
void feg_param_set(pat_t *p, uint32_t id, int32_t v);
extern volatile uint8_t eng_roll_n;      /* retrigger & roll: 0 off, else 1, 2 or 4 steps */
extern volatile uint32_t eng_mo[32], eng_mo_w;   /* the notes the pattern plays: track << 16 | note << 8 | velocity (0: off) */
extern uint32_t eng_mo_r;
extern uint8_t eng_voiced;               /* 1: for the FM-1's own loudspeaker (dsp/spk.h) */
extern uint8_t eng_dry;                  /* 1: without the room and the spread (dsp/room.h) */
extern int32_t *eng_usb; extern float eng_usb_gain;   /* the cable's own copy of the next render, at this level, its peaks left whole */
extern volatile uint8_t eng_clock_out;   /* the render counted a clock tick to send: taken by the platform side */
extern int16_t eng_scope[128];           /* the synth bus lately, for the screen */
extern int (*volatile eng_cpu2_run)(void (*fn)(uint32_t), uint32_t arg);   /* the second core, when there is one */
extern int (*volatile eng_cpu2_wait)(void);
float eng_lfo_shape(uint32_t w, float x);   /* wave w over two cycles, x 0..1: -1..1 */
extern volatile uint8_t eng_rec_on, eng_rec_track, eng_feg_rec;
void eng_rec_knob(uint32_t fegid);       /* a knob turned while recording a Free EG track */
