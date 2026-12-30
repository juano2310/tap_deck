#!/usr/bin/env python3
"""Bake Inter and JetBrains Mono into 4-bit alpha bitmap fonts for the screen.
Writes ../tapdeck/fonts_data.cpp. Run again after changing sizes, character sets or a drawing in
assets/icons. Needs freetype-py, fonttools, cairosvg and Pillow."""
import os
import sys
import freetype

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.join(HERE, "..", "..", "..", "assets", "fonts")
OUT = os.path.join(HERE, "..", "tapdeck", "fonts_data.cpp")
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "assets", "logo"))
sys.path.insert(0, os.path.join(HERE, "..", "..", "..", "assets", "icons"))
MARK = 0xE000   # the logo's tap sign, as one more glyph of the icon fonts

ASCII = [chr(c) for c in range(0x20, 0x7F)]
LATIN1 = [chr(c) for c in range(0xA1, 0x100)]
LATIN_A = [chr(c) for c in range(0x100, 0x180)]
PUNCT = list("\u2013\u2014\u2018\u2019\u201C\u201D\u2022\u2026\u2039\u203A\u2192\u00B7")
EXT = ASCII + LATIN1 + LATIN_A + PUNCT

DIGITS = list("0123456789% ")

SPECS = [  # name, file, pixel size, characters, space between letters in hundredths of the size
    ("fontNumber", "Inter-Medium.otf", 60, DIGITS, -2.5),
    ("fontHead", "Inter-Medium.otf", 24, EXT, -1.5),
    ("fontTitle", "Inter-Medium.otf", 21, EXT, -1),
    ("fontBody", "Inter-Medium.otf", 16, EXT, 0),
    ("fontLabel", "JetBrainsMono-Bold.ttf", 13, EXT, 6),
    ("fontData", "JetBrainsMono-Medium.ttf", 17, ASCII, 0),
    ("fontIcon", None, 128, None, 0),       # assets/icons/icons.py: what stands in a cover's place
    ("fontKey", None, 28, None, 0),         # and the signs on what is touched
]

def pack(bmp, alpha):
    """Appends a picture to a font's bitmap: 4 bits per pixel, rows padded to a byte."""
    w, h = alpha.size
    for y in range(h):
        row = [alpha.getpixel((x, y)) for x in range(w)]
        for x in range(0, w, 2):
            hi = (row[x] + 8) * 15 // 255 if row[x] < 247 else 15
            lo = 0
            if x + 1 < w:
                lo = (row[x + 1] + 8) * 15 // 255 if row[x + 1] < 247 else 15
            bmp.append((min(hi, 15) << 4) | min(lo, 15))

def bake_icons(name, px):
    """Drawings as glyphs. The middle of each is on the baseline: Glyph.yo ends at 127."""
    import icons
    import logo
    if name == "fontKey":
        drawings = [(icons.KEYS_FIRST + i, icons.alpha(d, px, icons.KEYS_PEN)) for i, (_, d) in enumerate(icons.KEYS)]
        w, h = logo.mark_box(small=True)                       # and the logo's mark, as wide as they are
        drawings.append((MARK, logo._png(logo.mark_svg("#FFFFFF", small=True), px, round(px * h / w)).getchannel("A")))
    else:
        drawings = [(icons.FIRST + i, icons.alpha(d, px, icons.STAGE_PEN)) for i, (_, d) in enumerate(icons.ICONS)]
        drawings += [(icons.STAGE_FIRST + i, icons.alpha(d, px, icons.STAGE_PEN)) for i, (_, d) in enumerate(icons.STAGE)]
        from PIL import Image
        w, h = logo.mark_box()
        wide = px * 3 // 4                                     # its lines are heavier than a drawing's: not as wide
        mark = Image.new("L", (px, px))
        mark.paste(logo._png(logo.mark_svg("#FFFFFF"), wide, round(wide * h / w)).getchannel("A"), ((px - wide) // 2, (px - round(wide * h / w)) // 2))
        drawings.append((MARK, mark))
    glyphs, bmp = [], bytearray()
    for cp, alpha in sorted(drawings, key=lambda d: d[0]):
        x0, y0, x1, y1 = alpha.getbbox()
        glyphs.append((cp, len(bmp), x1 - x0, y1 - y0, x0, alpha.height // 2 - y0, px * 64))
        pack(bmp, alpha.crop((x0, y0, x1, y1)))
    return glyphs, bytes(bmp), px // 2, px // 2

def bake(file, px, chars, spacing):
    face = freetype.Face(os.path.join(FONTS, file))
    face.set_pixel_sizes(0, px)
    glyphs, bmp = [], bytearray()
    for ch in sorted(set(chars), key=ord):
        if face.get_char_index(ord(ch)) == 0:
            continue
        face.load_char(ch, freetype.FT_LOAD_RENDER | freetype.FT_LOAD_TARGET_LIGHT)
        g = face.glyph
        b = g.bitmap
        w, h = b.width, b.rows
        off = len(bmp)
        for y in range(h):
            row = b.buffer[y * b.pitch:y * b.pitch + w]
            for x in range(0, w, 2):
                hi = (row[x] + 8) * 15 // 255 if row[x] < 247 else 15
                lo = 0
                if x + 1 < w:
                    lo = (row[x + 1] + 8) * 15 // 255 if row[x + 1] < 247 else 15
                bmp.append((min(hi, 15) << 4) | min(lo, 15))
        if face.is_fixed_width:                # whole pixels, so that all stay equally far apart
            advance = g.advance.x + round(px * spacing / 100) * 64
        else:                                  # as designed: FreeType rounds the other one to whole pixels
            advance = round(g.linearHoriAdvance / 1024 + px * 0.64 * spacing)
        glyphs.append((ord(ch), off, w, h, g.bitmap_left, g.bitmap_top, advance))
    asc = face.size.ascender >> 6
    desc = -(face.size.descender >> 6)
    return glyphs, bytes(bmp), asc, desc

def kerning(file, chars):
    """The pairs of letters the font sets closer or wider, as (a, b, 1/512 of the size)."""
    from fontTools.ttLib import TTFont
    font = TTFont(os.path.join(FONTS, file))
    cmap, em, gpos = font.getBestCmap(), font["head"].unitsPerEm, font["GPOS"].table
    names = {}
    for ch in chars:
        if ord(ch) in cmap:
            names.setdefault(cmap[ord(ch)], []).append(ord(ch))
    lookups = {i for f in gpos.FeatureList.FeatureRecord if f.FeatureTag == "kern" for i in f.Feature.LookupListIndex}
    pairs = {}
    for i in sorted(lookups):
        for table in gpos.LookupList.Lookup[i].SubTable:
            table = getattr(table, "ExtSubTable", table)
            if table.LookupType != 2:
                continue
            for n, first in enumerate(table.Coverage.glyphs):
                if first not in names:
                    continue
                if table.Format == 1:
                    found = [(r.SecondGlyph, r.Value1) for r in table.PairSet[n].PairValueRecord if r.SecondGlyph in names]
                else:
                    row = table.Class1Record[table.ClassDef1.classDefs.get(first, 0)].Class2Record
                    found = [(g, row[table.ClassDef2.classDefs.get(g, 0)].Value1) for g in names]
                for second, value in found:
                    pairs.setdefault((first, second), getattr(value, "XAdvance", 0) if value else 0)     # the first table that knows a pair counts
    out = []
    for (first, second), units in pairs.items():
        by = max(-128, min(127, round(units * 512 / em)))
        if abs(by) >= 5:                       # a quarter of a pixel at the largest size of a sentence
            out += [(a, b, by) for a in names[first] for b in names[second]]
    return sorted(out)

def main():
    o = ['// Generated by tools/mkfonts.py - do not edit.',
         '// Inter (c) The Inter Project Authors, JetBrains Mono (c) The JetBrains Mono Project Authors, both SIL OFL 1.1.',
         '#include "gfx.h"', '#if defined(ARDUINO)', '#include <pgmspace.h>', '#else', '#define PROGMEM', '#endif', 'namespace gfx {']
    total = 0
    pairs = kerning("Inter-Medium.otf", ASCII + LATIN1)
    total += 6 * len(pairs)
    o.append('static const Kern interKerns[] PROGMEM = {')
    for i in range(0, len(pairs), 12):
        o.append(' ' + ','.join('{%d,%d,%d}' % k for k in pairs[i:i + 12]) + ',')
    o.append('};')
    for name, file, px, chars, spacing in SPECS:
        glyphs, bmp, asc, desc = bake(file, px, chars, spacing) if file else bake_icons(name, px)
        total += len(bmp) + 12 * len(glyphs)
        o.append('static const uint8_t %s_bmp[] PROGMEM = {' % name)
        for i in range(0, len(bmp), 24):
            o.append(' ' + ','.join(str(v) for v in bmp[i:i + 24]) + ',')
        o.append('};')
        o.append('static const Glyph %s_glyphs[] PROGMEM = {' % name)
        for (cp, off, w, h, xo, yo, adv) in glyphs:
            o.append(' {%d,%d,%d,%d,%d,%d,%d},' % (off, cp, adv, w, h, xo, yo))
        o.append('};')
        kerns = ', interKerns, %d' % len(pairs) if file == "Inter-Medium.otf" else ''
        o.append('extern const Font %s = {%s_glyphs, %s_bmp, %d, %d, %d, %d%s};' % (name, name, name, len(glyphs), px, asc, desc, kerns))
    o.append('}  // namespace gfx')
    open(OUT, 'w').write('\n'.join(o) + '\n')
    print('fonts_data.cpp: %d fonts, %d pairs, about %d KB of flash' % (len(SPECS), len(pairs), total // 1024))

if __name__ == '__main__':
    main()
