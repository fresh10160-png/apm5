#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
cd "$(dirname "$0")/.." && for f in ldr_screen.c ldr_font.h; do cp "loader/$f" "../base/bsp/loader/$f"; done && gcc -std=c11 -O1 -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined tests/ldr_screen.c -o /tmp/ldr_screen && /tmp/ldr_screen "${1:-/tmp}"
