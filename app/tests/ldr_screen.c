/* SPDX-License-Identifier: MPL-2.0 */
/* The update screen (loader/ldr_screen.c) on a model of the panel: every state as a picture, and what must hold. Build and run: tests/ldr_screen.sh OUT_DIR */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
static uint16_t frame[240][240]; static uint32_t win[4], wx, wy, sent, outside; static uint8_t cmd;
static void fm1_lcd_hw_init(void) {}
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
static void fm1_lcd_wait(void) {}
static void fm1_lcd_deselect(void) {}
static void fm1_lcd_send_cmd(uint8_t c) { cmd = c; sent++; if (c == 0x2C) { wx = win[0]; wy = win[2]; } }
static void fm1_lcd_send_data(const void *p, uint32_t n)
{
    const uint8_t *b = p; uint32_t i;
    sent += n;
    if (cmd == 0x2A || cmd == 0x2B) { uint32_t *w = win + (cmd == 0x2B ? 2 : 0); w[0] = (uint32_t)b[0] << 8 | b[1]; w[1] = (uint32_t)b[2] << 8 | b[3]; if (w[1] > 239 || w[0] > w[1]) outside++; return; }
    if (cmd != 0x2C) return;
    for (i = 0; i + 1 < n; i += 2) { if (wx < 240 && wy < 240) frame[wy][wx] = (uint16_t)(b[i] << 8 | b[i + 1]); else outside++; if (++wx > win[1]) { wx = win[0]; wy++; } }
}
#define LDR_SCREEN_TEST 1
#include "../../base/bsp/loader/ldr_screen.c"
static int fails; static const char *dir;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("FAIL %s\n", m); } else printf("ok   %s\n", m); } while (0)
static void shot(const char *n) { char f[300]; FILE *o; int x, y; snprintf(f, sizeof f, "%s/%s.ppm", dir, n); if (!(o = fopen(f, "wb"))) return; fprintf(o, "P6 240 240 255\n"); for (y = 0; y < 240; y++) for (x = 0; x < 240; x++) { uint16_t c = frame[y][x]; fputc((c >> 11) * 255 / 31, o); fputc((c >> 5 & 63) * 255 / 63, o); fputc((c & 31) * 255 / 31, o); } fclose(o); }
static uint32_t lit(void) { uint32_t n = 0; int x, y; for (y = 199; y < 230; y++) for (x = 4; x < 236; x++) n += frame[y][x] == SCR_REC || frame[y][x] == SCR_HOT; return n / 12; }
int main(int n, char **a)
{
    uint32_t i, was, most = 0, s;
    dir = n > 1 ? a[1] : "/tmp";
    ldr_screen_init(); shot("u0"); CHECK(!lit(), "no step lit before the install");
    for (i = 0; i < SCR_SWEEP_POLLS * 6; i++) ldr_screen_tick();
    CHECK(lit() == STEP_H, "waiting: one step lit"); shot("u1");
    ldr_screen_progress(0, 577u); CHECK(!lit(), "the waiting light goes when the install starts");
    was = 0;
    for (i = 0; i <= 577u; i++) {
        char t[8]; s = sent; ldr_screen_heard(); ldr_screen_progress(i, 577u); s = sent - s; if (s > most) most = s;
        if (lit() < was) CHECK(0, "the steps only grow");
        was = lit();
        if (i == 100 || i == 213 || i == 368 || i == 540) { snprintf(t, sizeof t, "p%u", i); shot(t); }
        if (i == 368) {
            for (s = 0; s < SCR_LOST_POLLS; s++) ldr_screen_tick();
            shot("lost"); CHECK(scr_state == 1 && lit() == was, "a silent host: USB LOST, the steps kept"); s = sent; for (uint32_t q = 0; q < 9000; q++) ldr_screen_tick(); CHECK(sent == s, "said once");
            ldr_screen_heard(); CHECK(scr_state == 0, "and back at its next frame"); ldr_screen_progress(300, 577u); CHECK(lit() == was, "a resumed install keeps what is shown");
        }
    }
    CHECK(lit() == 16u * STEP_H && scr_pc == 100, "all sixteen at the end"); s = sent; ldr_screen_progress(577, 577); ldr_screen_heard(); CHECK(sent == s, "nothing sent when nothing changes");
    ldr_screen_done(); shot("done"); CHECK(!outside, "nothing drawn outside the panel"); printf("most sent for one step on: %u bytes\n", most);
    return fails != 0;
}
