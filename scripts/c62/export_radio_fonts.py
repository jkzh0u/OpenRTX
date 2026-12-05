#!/usr/bin/env python3
#
# SPDX-FileCopyrightText: Copyright 2020-2026 OpenRTX Contributors
#
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The C62 main screen fonts as a TypeScript module, for the web console's copy
# of the screen (website lib/c62/radioFonts.ts):
#   python3 scripts/c62/export_radio_fonts.py > radioFonts.ts
import re, base64, sys
SRC = __import__("os").path.join(__import__("os").path.dirname(__file__), "../../openrtx/include/fonts/")
FONTS = [
    ("tomThumb", "adafruit/TomThumb.h", "TomThumb"),
    ("u6", "adafruit/UbuntuRegular6pt7b.h", "UbuntuRegular6pt7b"),
    ("u8", "adafruit/UbuntuRegular8pt7b.h", "UbuntuRegular8pt7b"),
    ("u9", "adafruit/UbuntuRegular9pt7b.h", "UbuntuRegular9pt7b"),
    ("u10", "adafruit/UbuntuRegular10pt7b.h", "UbuntuRegular10pt7b"),
    ("u12", "adafruit/UbuntuRegular12pt7b.h", "UbuntuRegular12pt7b"),
    ("u16", "adafruit/UbuntuRegular16pt7b.h", "UbuntuRegular16pt7b"),
    ("sym5", "symbols/Symbols5pt7b.h", "Symbols5pt7b"),
    ("sym6", "symbols/Symbols6pt7b.h", "Symbols6pt7b"),
    ("sym8", "symbols/Symbols8pt7b.h", "Symbols8pt7b"),
]
out = []
for key, path, name in FONTS:
    s = open(SRC + path).read()
    s_nc = re.sub(r"//[^\n]*", "", s)
    s_nc = re.sub(r"/\*.*?\*/", "", s_nc, flags=re.S)
    bm = re.search(name + r"Bitmaps\[\][^=]*=\s*\{(.*?)\};", s_nc, re.S).group(1)
    data = bytes(int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]{2}", bm))
    gl = re.search(name + r"Glyphs\[\][^=]*=\s*\{(.*)\};", s_nc, re.S).group(1)
    gl = gl[: gl.index("};")] if "};" in gl else gl
    glyphs = [list(map(int, g)) for g in re.findall(r"\{\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*,\s*(-?\d+)\s*\}", gl)]
    fm = re.search(r"GFXfont\s+" + name + r"[^=]*=\s*\{([^}]*)\}", s_nc, re.S).group(1)
    parts = [p.strip() for p in fm.split(",")]
    first, last, yadv = (int(p, 0) for p in parts[2:5])
    assert len(glyphs) >= last - first + 1, (key, len(glyphs), first, last)
    glyphs = glyphs[: last - first + 1]
    flat = ",".join(str(v) for g in glyphs for v in g)
    out.append(f'  {key}: {{ first: {first}, last: {last}, yAdvance: {yadv}, bitmap: "{base64.b64encode(data).decode()}", glyphs: [{flat}] }},')
    print(key, len(data), "bytes", len(glyphs), "glyphs", file=sys.stderr)
print("""// The C62's own bitmap fonts (Super62 openrtx/include/fonts), exported by a
// script for the console's copy of the radio screen: Adafruit GFX format.
// TomThumb and the Adafruit GFX format: BSD licence, Adafruit Industries.
// Ubuntu Regular: Ubuntu Font Licence 1.0, Canonical. Symbols: OpenRTX.
// Generated: don't edit by hand.

export type GfxFont = {
  first: number;
  last: number;
  yAdvance: number;
  /** base64 of the packed 1-bit glyph bitmaps */
  bitmap: string;
  /** per glyph: bitmapOffset, width, height, xAdvance, xOffset, yOffset */
  glyphs: number[];
};

export const RADIO_FONTS = {""")
print("\n".join(out))
print("} satisfies Record<string, GfxFont>;")
