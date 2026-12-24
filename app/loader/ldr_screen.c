/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal; this face (C) 2026 Juso */
/* APM-5's own face for the update loader, in the place of felucca-bsp's loader/ldr_screen.c (build.sh puts it there): the panel of
 * the first page, its LED window with the percentage, the sixteen steps filling one after another as the app area is written. What
 * the lines say, and when, is as there: "UPDATING", "DO NOT UNPLUG", "DO NOT POWER OFF"; a host silent for 2 s turns them to "USB LOST",
 * "RECONNECT THE CABLE"; at the end "DONE", "RESTARTING". Drawn only when something changes, and only what does: nothing else in the
 * loader waits for it, and nothing it does can fail. Every buffer is in RAM (the SPI DMA reads RAM only). */
#ifndef LDR_SCREEN_TEST                             /* (tests/ldr_screen.c brings a model of the panel) */
#include "../boards/fm1/fm1_lcd_hw.h"
#endif
#include "../boards/fm1/fm1_lcd_init.h"
#include "ldr_font.h"

#define C565(r, g, b) ((uint16_t)(((r) & 0xF8) << 8 | ((g) & 0xFC) << 3 | (b) >> 3))
#define SCR_BG C565(24, 54, 78)                     /* the panel's blue, its orange, the LEDs' red: app.c's */
#define SCR_FG C565(250, 252, 255)
#define SCR_TX C565(178, 200, 218)
#define SCR_OR C565(232, 162, 56)
#define SCR_INK C565(16, 22, 30)
#define SCR_REC C565(255, 40, 44)
#define SCR_OFF C565(44, 10, 12)
#define SCR_BLK C565(10, 10, 12)
#define SCR_CELL C565(30, 36, 43)
#define SCR_HOT C565(255, 206, 196)
#define SCR_FRAME C565(120, 128, 138)
#define SCR_LOST_POLLS 4000u                        /* 2 s of loader.c's 0.5 ms USB polls without a frame */
#define SCR_SWEEP_POLLS 200u                        /* a step of the waiting light every 100 ms of polls, before the install */
#define SCR_PX 6720u                                /* the strip: 240 x 28 */
#define STEP_H 31u
#define DIG_W 42u
#define DIG_H 64u

static uint16_t scr_strip[SCR_PX];                  /* byte-swapped (the panel takes MSB first) */
static uint8_t scr_small[14];                      /* 14: a gamma curve (fm1_lcd_init.h) */
static uint8_t scr_dig[DIG_W * DIG_H];              /* a digit's plan: which segment (high half), how much of it (0..4) */
static uint8_t scr_led[3];                          /* the segments lit in each place */
static uint32_t scr_shown;                          /* rows of the steps lit, 16 x STEP_H in all */
static uint32_t scr_pc;                             /* the percentage drawn */
static uint32_t scr_quiet;                          /* polls since the host's last frame */
static uint32_t scr_wait, scr_sweep;                /* polls waiting; the waiting light's step + 1 (0: none) */
static uint8_t scr_on, scr_armed;                   /* armed: an install has started */
static uint8_t scr_state;                           /* 0 updating, 1 USB lost, 2 done */

static void scr_cmd(uint8_t c)
{
    fm1_lcd_send_cmd(c);
    fm1_lcd_wait();
    fm1_lcd_deselect();
}
static void scr_data(const void *p, uint32_t n)     /* n > 0 */
{
    fm1_lcd_send_data(p, n);
    fm1_lcd_wait();
    fm1_lcd_deselect();
}
static void scr_window(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1)
{
    scr_small[0] = (uint8_t)(x0 >> 8); scr_small[1] = (uint8_t)x0;
    scr_small[2] = (uint8_t)(x1 >> 8); scr_small[3] = (uint8_t)x1;
    scr_cmd(0x2A);
    scr_data(scr_small, 4);
    scr_small[4] = (uint8_t)(y0 >> 8); scr_small[5] = (uint8_t)y0;
    scr_small[6] = (uint8_t)(y1 >> 8); scr_small[7] = (uint8_t)y1;
    scr_cmd(0x2B);
    scr_data(scr_small + 4, 4);
    scr_cmd(0x2C);
}
static uint16_t scr_swap(uint16_t c) { return (uint16_t)((c >> 8) | (c << 8)); }
static uint16_t scr_mix(uint16_t a, uint16_t b, uint32_t k, uint32_t n)      /* k of n b over a, for the panel */
{
    uint32_t r = ((uint32_t)(a >> 11) * (n - k) + (uint32_t)(b >> 11) * k) / n, g = ((uint32_t)(a >> 5 & 63) * (n - k) + (uint32_t)(b >> 5 & 63) * k) / n;
    return scr_swap((uint16_t)(r << 11 | g << 5 | ((uint32_t)(a & 31) * (n - k) + (uint32_t)(b & 31) * k) / n));
}
static void scr_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t i, n = w * h, k = SCR_PX;
    for (i = 0; i < k && i < n; i++)
        scr_strip[i] = scr_swap(c);
    scr_window(x, y, x + w - 1u, y + h - 1u);
    for (; n; n -= k) {
        if (k > n)
            k = n;
        scr_data(scr_strip, k * 2u);
    }
}
/* one line in the middle of w columns from x, those columns cleared; h at most SCR_PX / w */
static void scr_text(uint32_t x, uint32_t y, uint32_t w, uint32_t h, const char *s, const ldr_glyph_t *f, const uint8_t *d, uint16_t c, uint16_t bg)
{
    uint32_t i, k, len = 0, at;
    const ldr_glyph_t *g;
    for (i = 0; i < w * h; i++)
        scr_strip[i] = scr_swap(bg);
    for (i = 0; s[i]; i++) {
        for (g = f; g->c && g->c != s[i]; g++) {}
        len += g->c ? g->adv + 1u : 4u;
    }
    at = len < w ? (w - len) / 2u : 0;
    for (i = 0; s[i]; i++) {
        for (g = f; g->c && g->c != s[i]; g++) {}
        for (k = 0; g->c && k < g->w * h; k++) {
            uint32_t v = d[g->at + (k >> 2)] >> (k & 3u) * 2u & 3u, px = at + k % g->w;
            if (v && px < w)
                scr_strip[k / g->w * w + px] = scr_mix(bg, c, v, 3);
        }
        at += g->c ? g->adv + 1u : 4u;
    }
    scr_window(x, y, x + w - 1u, y + h - 1u);
    scr_data(scr_strip, w * h * 2u);
}
/* the big line, the strip under it, the two below the window */
static void scr_lines(const char *big, const char *strip, uint16_t sc, const char *a, const char *b)
{
    scr_text(0, 10, 240, SCR_BIG_H, big, SCR_BIG, SCR_BIG_D, SCR_FG, SCR_BG);
    scr_fill(0, 40, 240, 18, sc);
    scr_text(0, 43, 240, SCR_TXT_H, strip, SCR_TXT, SCR_TXT_D, SCR_INK, sc);
    scr_text(0, 157, 240, SCR_TXT_H, a, SCR_TXT, SCR_TXT_D, SCR_FG, SCR_BG);
    scr_text(0, 175, 240, SCR_TXT_H, b, SCR_TXT, SCR_TXT_D, SCR_TX, SCR_BG);
}
static void scr_plan(void)                          /* seven segments, bevelled where they meet, leaning a little */
{
    static const int8_t H[3] = {5, 32, 59}, V[4][3] = {{31, 5, 32}, {31, 32, 59}, {5, 32, 59}, {5, 5, 32}};   /* in the middle of a stroke; A, G, D; B, C, E, F */
    uint32_t x, y, s;
    for (y = 0; y < DIG_H; y++) for (x = 0; x < DIG_W; x++) {
        uint32_t seg = 0, n = 0;
        for (s = 0; s < 4u; s++) {                  /* quarters of a pixel, sixteenths of its size */
            int32_t py = (int32_t)(y * 16u + (s >> 1) * 8u + 4u), px = (int32_t)(x * 16u + (s & 1u) * 8u + 4u) - (DIG_H * 16 - py) / 11, i;
            for (i = 0; i < 7; i++) {
                int32_t u, v, in;
                if (i < 3) { v = py - H[i] * 16; v = v < 0 ? -v : v; in = v < 66 && px > 5 * 16 + v + 12 && px < 31 * 16 - v - 12; }
                else { u = px - V[i - 3][0] * 16; u = u < 0 ? -u : u; in = u < 66 && py > V[i - 3][1] * 16 + u + 12 && py < V[i - 3][2] * 16 - u - 12; }
                if (in) { static const uint8_t ID[7] = {1, 7, 4, 2, 3, 5, 6}; seg = ID[i]; n++; }
            }
        }
        scr_dig[y * DIG_W + x] = (uint8_t)(seg << 4 | n);
    }
}
static void scr_digit(uint32_t k, uint32_t lit)     /* place k of the LED window */
{
    uint32_t i;
    for (i = 0; i < DIG_W * DIG_H; i++) {
        uint32_t s = scr_dig[i] >> 4, n = scr_dig[i] & 15u;
        scr_strip[i] = scr_mix(SCR_BLK, s && lit >> (s - 1u) & 1u ? SCR_REC : SCR_OFF, n, 4);
    }
    scr_window(41u + k * 44u, 75, 41u + k * 44u + DIG_W - 1u, 75u + DIG_H - 1u);
    scr_data(scr_strip, DIG_W * DIG_H * 2u);
    scr_led[k] = (uint8_t)lit;
}
static void scr_percent(uint32_t pc)                /* 0 .. 100 */
{
    static const uint8_t D[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    uint32_t v[3] = {pc >= 100u ? D[1] : 0u, pc >= 10u ? D[pc / 10u % 10u] : 0u, D[pc % 10u]}, k;
    for (k = 0; k < 3u; k++)
        if (v[k] != scr_led[k])
            scr_digit(k, v[k]);
}
static uint32_t scr_step_x(uint32_t i) { return 4u + i * 14u + (i >> 2) * 3u; }                /* as on the first page */
static void scr_step(uint32_t i, uint32_t h, uint16_t c)       /* step i lit h rows high */
{
    if (h < STEP_H)
        scr_fill(scr_step_x(i), 199, 12, STEP_H - h, SCR_CELL);
    if (h)
        scr_fill(scr_step_x(i), 199u + STEP_H - h, 12, h, c);
}
static void ldr_screen_init(void)
{
    uint32_t i, k;
    fm1_lcd_hw_init();                              /* pins, backlight on, SPI1 */
    fm1_delay_ms(20);
    for (i = 0; i < sizeof FM1_LCD_INIT; i += 2u + FM1_LCD_INIT[i + 1u]) {   /* the panel's setup */
        const uint8_t *c = &FM1_LCD_INIT[i];
        if (c[0] == FM1_LCD_INIT_WAIT) {
            fm1_delay_ms(c[2]);
            continue;
        }
        scr_cmd(c[0]);
        for (k = 0; k < c[1]; k++)                  /* to RAM first: the SPI DMA reads RAM only */
            scr_small[k] = c[2u + k];
        if (c[1])
            scr_data(scr_small, c[1]);
    }
    scr_plan();
    scr_fill(0, 0, 240, 240, SCR_BG);
    scr_lines("UPDATING", "NEW FIRMWARE", SCR_OR, "DO NOT UNPLUG", "DO NOT POWER OFF");
    scr_fill(29, 65, 182, 84, SCR_FRAME);
    scr_fill(31, 67, 178, 80, SCR_BLK);
    for (k = 0; k < 3u; k++)
        scr_digit(k, 0);
    scr_percent(0);
    scr_text(177, 115, 26, SCR_BIG_H, "%", SCR_BIG, SCR_BIG_D, SCR_REC, SCR_BLK);
    scr_fill(2, 197, 236, 35, SCR_BLK);
    for (i = 0; i < 16u; i++)
        scr_step(i, 0, SCR_REC);
    scr_cmd(0x29);                                  /* DISPON */
    scr_on = 1;
}
/* the steps and the percentage only grow: a resumed install starts below what is shown and keeps it */
static void ldr_screen_progress(uint32_t done, uint32_t total)
{
    uint32_t to, pc, i;
    if (!scr_on || !total)
        return;
    if (!scr_armed && scr_sweep)                    /* the install starts: the waiting light goes */
        scr_step(scr_sweep - 1u, 0, SCR_REC);
    scr_armed = 1;
    to = done >= total ? 16u * STEP_H : done * (16u * STEP_H) / total;       /* < 2^32: total <= 2 MiB */
    pc = done >= total ? 100u : done * 100u / total;
    if (to > scr_shown) {
        for (i = scr_shown / STEP_H; i < 16u && i * STEP_H < to; i++) {
            uint32_t h = to - i * STEP_H, old = scr_shown > i * STEP_H ? scr_shown - i * STEP_H : 0;
            if (h >= STEP_H) {                      /* full: red, and a line under each beat that is */
                scr_step(i, STEP_H, SCR_REC);
                if ((i & 3u) == 3u)
                    scr_fill(scr_step_x(i - 3u), 234, 54, 2, SCR_OR);
            } else
                scr_fill(scr_step_x(i), 199u + STEP_H - h, 12, h - old, SCR_HOT);
        }
        scr_shown = to;
    }
    if (pc > scr_pc) {
        scr_percent(pc);
        scr_pc = pc;
    }
}
/* a frame from the host (cheap: called for each one) */
static void ldr_screen_heard(void)
{
    scr_quiet = 0;
    if (scr_state == 1u) {
        scr_state = 0;
        scr_lines("UPDATING", "NEW FIRMWARE", SCR_OR, "DO NOT UNPLUG", "DO NOT POWER OFF");
    }
}
/* one USB poll (0.5 ms) without a frame: before the install a light runs along the steps; an install whose host stays silent 2 s is
 * shown lost, once */
static void ldr_screen_tick(void)
{
    if (!scr_on)
        return;
    if (!scr_armed) {
        if (++scr_wait >= SCR_SWEEP_POLLS) {
            scr_wait = 0;
            if (scr_sweep)
                scr_step(scr_sweep - 1u, 0, SCR_REC);
            scr_sweep = scr_sweep % 16u + 1u;
            scr_step(scr_sweep - 1u, STEP_H, SCR_REC);
        }
        return;
    }
    if (scr_state || ++scr_quiet < SCR_LOST_POLLS)
        return;
    scr_state = 1;
    scr_lines("USB LOST", "PAUSED", SCR_REC, "RECONNECT THE CABLE", "DO NOT POWER OFF");
}
/* written and verified: the app starts next */
static void ldr_screen_done(void)
{
    if (!scr_on)
        return;
    ldr_screen_progress(1, 1);
    scr_state = 2;
    scr_lines("DONE", "RESTARTING", SCR_OR, "", "");
}
