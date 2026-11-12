#!/usr/bin/env python3
"""
Generate include/roboto_2bpp.h from system Roboto TrueType fonts
with native 2-bit-per-pixel (4-level) FreeType sub-pixel coverage.
"""

import os

from PIL import Image, ImageDraw, ImageFont

FONTS = [
    ("kRobotoBold10",   "/usr/share/fonts/truetype/Roboto-Bold.ttf",   11, 0x20, 0x7E),
    ("kRobotoMedium16", "/usr/share/fonts/truetype/Roboto-Medium.ttf", 18, 0x20, 0x7E),
    ("kRobotoBold16",   "/usr/share/fonts/truetype/Roboto-Bold.ttf",   18, 0x20, 0x7E),
    ("kRobotoBold22",   "/usr/share/fonts/truetype/Roboto-Bold.ttf",   22, 0x20, 0x7E),
    ("kRobotoBold36",   "/usr/share/fonts/truetype/Roboto-Bold.ttf",   40, 0x20, 0x7E),
]


def main():
    out_lines = [
        "#pragma once",
        "#include <Arduino.h>",
        "",
        "// Native 2-bit-per-pixel (4-level) FreeType-rasterized Roboto fonts.",
        "// Source typeface: Roboto (Copyright 2011 Google Inc., Licensed under Apache License 2.0).",
        "// Packed 4 pixels per byte (bits 7:6 = pixel 0, bits 5:4 = pixel 1, bits 3:2 = pixel 2, bits 1:0 = pixel 3).",
        "// Coverage levels:",
        "//   0 = Background (White / Red)",
        "//   1 = Outer AA fringe (TONE_GRAY_LIGHT on White, TONE_RED_LIGHT on Red)",
        "//   2 = Inner AA edge   (TONE_GRAY_DARK on White, Solid White cutout on Red)",
        "//   3 = Solid core      (Solid Black on White, Solid White cutout on Red)",
        "struct EpdGlyph2bpp {",
        "    uint32_t bitmapOffset;",
        "    uint8_t  width;",
        "    uint8_t  height;",
        "    int8_t   xAdvance;",
        "    int8_t   xOffset;",
        "    int8_t   yOffset;",
        "};",
        "",
        "struct EpdFont2bpp {",
        "    const uint8_t*      bitmap;",
        "    const EpdGlyph2bpp* glyphs;",
        "    uint8_t             first;",
        "    uint8_t             last;",
        "    uint8_t             yAdvance;",
        "};",
        "",
    ]

    total_bytes = 0
    for name, path, px_size, first_ch, last_ch in FONTS:
        font = ImageFont.truetype(path, px_size)
        ascent, descent = font.getmetrics()
        bitmap_bytes = []
        glyph_entries = []

        for code in range(first_ch, last_ch + 1):
            ch = chr(code)
            bbox = font.getbbox(ch)
            x_adv = round(font.getlength(ch))
            if bbox is None:
                glyph_entries.append((len(bitmap_bytes), 0, 0, x_adv, 0, 0))
                continue
            x0, y0, x1, y1 = bbox
            w = x1 - x0
            h = y1 - y0
            if w <= 0 or h <= 0:
                glyph_entries.append((len(bitmap_bytes), 0, 0, x_adv, 0, 0))
                continue

            img = Image.new("L", (w, h), 0)
            draw = ImageDraw.Draw(img)
            draw.text((-x0, -y0), ch, fill=255, font=font)

            offset = len(bitmap_bytes)
            accum = 0
            shift = 6
            for py in range(h):
                for px in range(w):
                    v = img.getpixel((px, py))
                    if v >= 200:
                        t = 3
                    elif v >= 120:
                        t = 2
                    elif v >= 52:
                        t = 1
                    else:
                        t = 0
                    accum |= (t << shift)
                    if shift == 0:
                        bitmap_bytes.append(accum)
                        accum = 0
                        shift = 6
                    else:
                        shift -= 2
            if shift != 6:
                bitmap_bytes.append(accum)

            y_off = y0 - ascent
            x_off = x0
            glyph_entries.append((offset, w, h, x_adv, x_off, y_off))

        total_bytes += len(bitmap_bytes)
        print(
            f"Generated {name} ({px_size}px): {len(bitmap_bytes)} bitmap bytes, ascent={ascent}, descent={descent}"
        )

        out_lines.append(f"static const uint8_t {name}Bitmaps[] PROGMEM = {{")
        for i in range(0, len(bitmap_bytes), 16):
            chunk = ", ".join(f"0x{b:02X}" for b in bitmap_bytes[i : i + 16])
            out_lines.append(f"    {chunk},")
        out_lines.append("};")
        out_lines.append("")

        out_lines.append(f"static const EpdGlyph2bpp {name}Glyphs[] PROGMEM = {{")
        for idx, (off, w, h, xa, xo, yo) in enumerate(glyph_entries):
            ch_repr = chr(first_ch + idx)
            if ch_repr == "\\":
                ch_repr = "\\\\"
            out_lines.append(
                f"    {{ {off:5d}, {w:2d}, {h:2d}, {xa:2d}, {xo:3d}, {yo:4d} }}, // 0x{first_ch+idx:02X} '{ch_repr}'"
            )
        out_lines.append("};")
        out_lines.append("")

        out_lines.append(f"static const EpdFont2bpp {name} PROGMEM = {{")
        out_lines.append(
            f"    {name}Bitmaps, {name}Glyphs, 0x{first_ch:02X}, 0x{last_ch:02X}, {ascent + descent}"
        )
        out_lines.append("};")
        out_lines.append("")

    script_dir = os.path.dirname(os.path.abspath(__file__))
    header_path = os.path.normpath(os.path.join(script_dir, "..", "include", "roboto_2bpp.h"))
    with open(header_path, "w") as f:
        f.write("\n".join(out_lines) + "\n")
    print(f"Wrote {header_path} (total bitmap size: {total_bytes} bytes)")


if __name__ == "__main__":
    main()
