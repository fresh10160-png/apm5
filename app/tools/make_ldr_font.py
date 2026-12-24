#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
"""The update screen's letters: only those its lines need, four shades (2 bits a pixel), out of Barlow Semi Condensed (OFL). Writes loader/ldr_font.h."""
import os
from PIL import Image, ImageDraw, ImageFont
H = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); F = H + '/../base/assets/fonts/BarlowSemiCondensed-Bold.ttf'
def font(name, px, chars):
    f = ImageFont.truetype(F, px); top = min(f.getbbox(c)[1] for c in chars); bot = max(f.getbbox(c)[3] for c in chars); h = bot - top; data = []; rows = []
    for c in sorted(chars):
        l, _, r, _ = f.getbbox(c); w = r - l; im = Image.new('L', (w, h)); ImageDraw.Draw(im).text((-l, -top), c, 255, f); px_ = [min(3, (v * 3 + 128) // 255) for v in im.tobytes()]
        rows.append(f"{{'{c}',{w},{round(f.getlength(c))},{len(data)}}}")
        for i in range(0, len(px_), 4): data.append(sum(v << 2 * k for k, v in enumerate(px_[i:i + 4])))
    return h, len(data), f'#define {name}_H {h}\nstatic const uint8_t {name}_D[{len(data)}] = {{{",".join(map(str, data))}}};\nstatic const ldr_glyph_t {name}[{len(rows) + 1}] = {{{", ".join(rows)}, {{0, 0, 0, 0}}}};\n'
a = font('SCR_BIG', 28, set('UPDATINGUSBLOSTDONE%')); b = font('SCR_TXT', 15, set('NEWFIRMWAREDONOTUNPLUGPOWEROFFRECONNECTTHECABLERESTARTINGPAUSED'))
open(H + '/loader/ldr_font.h', 'w').write('/* made by tools/make_ldr_font.py from Barlow Semi Condensed Bold (SIL Open Font License 1.1, base/assets/fonts) */\ntypedef struct { char c; uint8_t w, adv; uint16_t at; } ldr_glyph_t;\n' + a[2] + b[2]); print('big', a[:2], 'text', b[:2])
