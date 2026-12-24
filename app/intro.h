/* SPDX-License-Identifier: MPL-2.0 */
/* The start: a dark panel wakes up. The LED window tests its segments, the orange strip runs across, the name lights letter by letter,
 * a wave rises under it and the sixteen steps come on, each where the first page has its own. The synth plays from the first moment;
 * a key, a button or a knob ends it. */
#define INTRO_MS 1900
static uint32_t intro_t0;
static uint8_t intro_on;
static void slab(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t cut, uint16_t c)    /* a box, corners cut: 1 top left, 2 top right, 4 bottom left, 8 bottom right */
{
    int32_t j;
    for (j = 0; j < h; j++) {
        int32_t e = j < 7 ? 7 - j : 0, f = j >= h - 7 ? j - h + 8 : 0, l = (cut & 1u ? e : 0) + (cut & 4u ? f : 0);
        cv_rect(x + l, y + j, w - l - (cut & 2u ? e : 0) - (cut & 8u ? f : 0), 1, c);
    }
}
static void letter(uint32_t k, int32_t x, int32_t y, uint16_t c)     /* A P M - 5 */
{
    switch (k) {
    case 0: slab(x, y, 40, 48, 3, c); slab(x + 10, y + 9, 20, 15, 3, COL_BG); cv_rect(x + 10, y + 33, 20, 15, COL_BG); break;
    case 1: slab(x, y, 40, 34, 10, c); cv_rect(x, y + 34, 10, 14, c); slab(x + 10, y + 9, 20, 16, 10, COL_BG); break;
    case 2: slab(x, y, 52, 48, 3, c); cv_rect(x + 10, y + 9, 11, 39, COL_BG); cv_rect(x + 31, y + 9, 11, 39, COL_BG); break;
    case 3: cv_rect(x, y + 20, 16, 9, c); break;
    default: cv_rect(x, y, 40, 9, c); cv_rect(x, y + 9, 10, 10, c); slab(x, y + 19, 40, 29, 10, c); slab(x, y + 28, 30, 11, 10, COL_BG);
    }
}
static int32_t ramp(int32_t ms, int32_t at, int32_t len, int32_t to)  /* 0 .. to, fast, then slower */
{
    int32_t f = ms <= at ? 0 : ms >= at + len ? 256 : (ms - at) * 256 / len;
    return (f * (512 - f) >> 8) * to >> 8;
}
static void draw_intro(int32_t ms)
{
    static const uint8_t LX[5] = {14, 60, 106, 164, 186};
    int32_t i, x, w = ramp(ms, 60, 380, 240), run = (ms - 120) / 28, again = (ms - 1000) / 28, a = ramp(ms, 640, 420, 21);
    char t[8];
    cv_begin(240, 96, COL_BG);           /* the display, the strip, the name's upper part */
    if (ms >= 860) draw_head();          /* the pattern it starts on */
    else {
        cv_rect(3, 3, 82, 36, RGB(120, 128, 138));
        itoa_(1000 + (ms * 7919 >> 3) % 9000, t);
        led_text(4, 4, ms < 40 ? "" : ms < 380 ? "8.8.8.8." : t);
    }
    cv_rect(0, 42, 240, 15, COL_PAN);
    cv_rect(0, 42, w, 15, COL_OR);
    if (w > 150) {                       /* the series' sign, a box with one half filled; its name, the version */
        cv_rect(7, 45, 5, 9, COL_INK); cv_rect(13, 45, 5, 9, COL_INK); cv_rect(14, 46, 3, 7, COL_OR);
        cv_text(23, 42, &FONT_XS, "HALFBOX  SERIES", COL_INK);
    }
    if (w > 236) cv_text(234 - text_w(&FONT_XS, APP_VERSION), 42, &FONT_XS, APP_VERSION, COL_INK);
    if (w && w < 240) cv_rect(w - 5, 42, 5, 15, COL_HI);
    for (x = 0; x < 2; x++) {            /* the name lies across both parts */
        if (x) { cv_begin(240, 76, COL_BG); cv_oy = -96; }
        for (i = 0; i < 5; i++) {
            int32_t q = ms - 330 - i * 75;
            if (q >= 0) letter((uint32_t)i, LX[i] + 2, 73, COL_PAN);
            letter((uint32_t)i, LX[i], 71, q < 0 ? RGB(18, 44, 65) : q < 70 ? COL_REC : q < 140 ? RGB(255, 206, 196) : COL_HI);
        }
        if (!x) cv_blit(0, 0);
    }
    if (a) {                             /* a saw through a filter that rings, more and more open */
        int32_t end = ramp(ms, 640, 500, 240), py = 0;
        for (x = 0; x < end; x++) {
            float p = (float)x * (1.0f / 48.0f) + (float)ms * 0.0016f, s, k = 3.0f + (float)ms * 0.0026f;
            int32_t y;
            p -= fm_floorf(p);
            s = 0.62f - 1.24f * p + 0.75f * fm_expf(-5.0f * p) * fm_sin_turns(p * k);
            y = 155 - (int32_t)(s * (float)a);
            if (x) cv_line(x - 1, py, x, y, COL_OR);
            if (x) cv_line(x - 1, py + 1, x, y + 1, COL_OR);
            py = y;
        }
    }
    cv_oy = 0;
    cv_blit(0, 96);
    cv_begin(240, 68, COL_BG);           /* the steps, lit from the first to the last and once more */
    cv_rect(2, 25, 236, 35, COL_BLK);
    for (i = 0; i < 16; i++) {
        const uint8_t *q = P.seq[0];
        int32_t h = 4 + q[Q_VEL + i] * 27 / 127, on = !q[Q_MUTE + i] && i < run && ms > 0, head = i == run || i == again;
        x = 4 + i * 14 + (i >> 2) * 3;
        if (i == run || (i < run && i > run - 4)) h = 31;
        cv_rect(x, 27, 12, 31, on ? RGB(92, 18, 20) : RGB(30, 36, 43));
        if (ms > 0 && (on || head || (i < run && i > run - 4))) cv_rect(x, 58 - h, 12, h, head ? RGB(255, 206, 196) : COL_REC);
        if (!(i & 3)) cv_rect(x, 62, ms > 0 && i < run ? 53 : 0, 2, COL_OR);
    }
    cv_blit(0, 172);
}
void app_splash(void)                    /* at power-on, before the sound is up: the panel, dark */
{
    lcd_fill(0, 0, 240, 240, COL_BG);
    draw_intro(0);
}
