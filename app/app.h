/* SPDX-License-Identifier: MPL-2.0 */
/* APM-5's half of the contract with fm1-base (device/unity.c, host/plat_host.c) */
#pragma once
#include <stdint.h>
#define APP_GAIN(m) (((m) * (m) >> 12) * (m) >> 12)    /* MASTER's law: the cube, 18 dB down in the middle; the square was loud all the way */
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
#define APP_STORE_MAP {0xFC000u, 0xDE000u}
/* sound goes first: the program and its sounds have the flash up to 0xDE000 (fm1.toml). What is saved lies behind them, 2 KB each:
 * the ten Songs from 0xE5000, the 36 user patterns from 0xEA000, to 0xFC000. More patterns than that live on the phone */
#define NUSER 36u
#define USER_AT(s) (0xEA000u + (s) * 2048u)
#define SONG_AT 0xE5000u
#define SONG_1 128u                      /* the first Song's number on the wire, behind room for 128 patterns, as ever */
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
