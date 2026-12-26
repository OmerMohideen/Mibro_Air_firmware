"""Makes src/gfx/fonts.c from the Outfit font. Needs pillow.

Use:  python3 firmware/fonts/make_fonts.py
Add characters or sizes at the end of this file. Pixels are stored with 16 shades, two in each byte.
"""

from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
FILES = {500: "Outfit-Medium.ttf"}
LETTERS = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
HEAD = '/* Made by firmware/fonts/make_fonts.py. Do not change by hand. */\n#include "gfx/fonts.h"\n\n'


def pack(image, w, h):
    """16 shades: the left pixel in the high half of each byte."""
    stride = (w + 1) // 2
    rows = bytearray(stride * h)
    for y in range(h):
        for x in range(w):
            shade = (image.getpixel((x, y)) * 15 + 127) // 255
            rows[y * stride + x // 2] |= shade << (0 if x & 1 else 4)
    return rows


def font(name, weight, size, chars):
    """The C source of one font, and how many bytes it takes in the watch."""
    face = ImageFont.truetype(str(HERE / FILES[weight]), size)
    data, glyphs = bytearray(), []
    for c in chars:
        left, top, right, bottom = face.getbbox(c, anchor="ls")
        w, h = max(right - left, 0), max(bottom - top, 0)
        image = Image.new("L", (max(w, 1), max(h, 1)))
        ImageDraw.Draw(image).text((-left, -top), c, 255, font=face, anchor="ls")
        advance = round(face.getlength(c)) + (c == " ")
        glyphs.append((w, h, left, top, advance, len(data)))
        data += pack(image, w, h)

    table = ",".join("{" + ",".join(map(str, g)) + "}" for g in glyphs)
    names = "".join("\\" + c if c in '\\"' else c for c in chars)
    source = (
        f"static const Glyph {name}_g[]={{{table}}};\n"
        f"static const unsigned char {name}_d[]={{{','.join(map(str, data))}}};\n"
        f'const Font {name}={{"{names}",{name}_g,{name}_d}};\n'
    )
    return source, len(data) + 8 * len(glyphs)


def main():
    fonts = [
        font("F64", 500, 64, "0123456789:."),
        font("F28", 500, 28, "0123456789%LBPM.-mdegap"),
        font("F18", 500, 18, "0123456789:/+-.%= " + LETTERS),
        font("F14", 500, 14, "0123456789:/+-.% " + LETTERS + ",'!?()&\"@$"),
    ]
    text = HEAD + "".join(source for source, _ in fonts)
    (HERE.parent / "src/gfx/fonts.c").write_text(text, encoding="ascii", newline="\n")
    print("font bytes", sum(size for _, size in fonts))


if __name__ == "__main__":
    main()
