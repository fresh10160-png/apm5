/* SPDX-License-Identifier: MPL-2.0 */
/* APM-5's half of the contract with fm1-base (device/unity.c, host/plat_host.c) */
#pragma once
#include <stdint.h>
#include "plat.h"
#define APP_NAME "APM-5"
#define APP_SPLASH_RGB RGB(232, 162, 56)
#define APP_SPLASH                       /* the boot screen is the first picture of the intro (intro.h) */
void app_splash(void);
#define APP_BLOCK 256u
#define APP_TOUCH
#define APP_CANVAS_PX (240u * 100u)
#define APP_SYSEX_BYTE
#define APP_SYSEX
int app_sysex(const uint8_t *p, uint32_t n);
#define APP_USB_CAPTURE
const int32_t *app_usb_capture(const int32_t *lr, uint32_t n);
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}
/* the 128 user patterns, 2 KB each: the sounds have the flash up to 0xB0000 (fm1.toml), so U.051 .. U.128 lie where they always did, 0xB0000 .. 0xD6FFF,
 * U.001 .. U.046 at 0xE5000 .. 0xFBFFF and U.047 .. U.050 at 0xDE000 .. 0xDFFFF */
#define USER_AT(s) ((s) < 46u ? 0xE5000u + (s) * 2048u : (s) < 50u ? 0xDE000u + ((s) - 46u) * 2048u : 0x97000u + (s) * 2048u)
#define NUSER 128u
#define SONG_AT 0xD7000u                 /* the ten Songs, 2 KB each, to 0xDC000 */
#define NSONG 10u
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
void app_sysex_byte(uint8_t b);
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
