"""The Tap Deck logo: the tap sign, a ring with three waves on each side.

    python assets/logo/logo.py      # writes every file below again

This file is the one place the drawing is defined. It writes
  assets/logo/tapdeck_mark.svg, tapdeck_mark_ink.svg      the mark, light for dark grounds and dark for light ones
  assets/logo/tapdeck_mark_small.svg, ..._small_ink.svg   the mark with two waves, for signs under 60 px wide, in both inks
  assets/logo/tapdeck_icon.svg                            the app icon
  assets/logo/png/                                        the same as PNG, and sheet.png, an overview
  app/tool/icons/                                         launcher icons, copied in by app/tool/setup_platforms.dart
and the face plate artwork (tapdeck-*/case/artwork.py) imports it for the tap sign in the tap zone.

The mark stands alone: it is never set beside the name.
"""
import io
import math
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")

# The tap sign: a ring with three waves on each side, drawn with a round pen. Radii are to the middle of each stroke
RING_R, WAVE_R, PEN, SWEEP = 2.3, (6.0, 9.4, 12.8), 2.0, 48.0      # SWEEP: each wave runs this many degrees up and down
SIGN_W = 2 * WAVE_R[-1] + PEN         # its width in these units: 27.6
# Under about 60 px the three waves run together, so small icons get two waves and a heavier pen
SMALL_RING, SMALL_WAVES, SMALL_PEN = 2.6, (7.0, 11.4), 2.6
STEM = min(PEN, WAVE_R[1] - WAVE_R[0] - PEN)      # the thinnest part of the drawing: the gap between two waves

INK = "#F2F1EC"                       # fox-text: the mark on a dark ground
GROUND = "#0A0A09"                    # fox-bg: the app icon's ground, and the mark on a light ground


def _scaled(width, pen, small):
    """ring radius, wave radii and pen, in output units, for a sign `width` wide"""
    ring, waves, own = (SMALL_RING, SMALL_WAVES, SMALL_PEN) if small else (RING_R, WAVE_R, PEN)
    if pen is None:                                   # the logo's own weight
        k = width / (2 * waves[-1] + own)
        pen = own * k
    else:                                             # a pen chosen by the caller, for large prints
        k = (width - pen) / (2 * waves[-1])
    return ring * k, [r * k for r in waves], pen


def sign_size(width, pen=None, small=False):
    """(height, pen, narrowest gap between two strokes) of the tap sign drawn `width` wide"""
    ring, waves, pen = _scaled(width, pen, small)
    gaps = [waves[0] - ring] + [b - a for a, b in zip(waves, waves[1:])]
    return 2 * waves[-1] * math.sin(math.radians(SWEEP)) + pen, pen, min(gaps) - pen


def width_for(height, pen, small=False):
    """how wide the tap sign is that is `height` tall when drawn with `pen`"""
    flat = sign_size(1.0, 0.0, small)[0]                   # without the pen's width, it scales
    return (height - pen) / flat + pen


def sign_path(cx, cy, width, pen=None, small=False):
    """The tap sign alone, centred on (cx, cy). Fill it with fill-rule evenodd, for the ring's hole."""
    ring, waves, pen = _scaled(width, pen, small)
    h = pen / 2
    a = math.radians(SWEEP)
    d = []
    for r in (ring + h, ring - h):                         # the ring: two circles
        d.append("M%.3f %.3f A%.3f %.3f 0 1 0 %.3f %.3f A%.3f %.3f 0 1 0 %.3f %.3f Z" % (cx - r, cy, r, r, cx + r, cy, r, r, cx - r, cy))
    for r in waves:
        for side in (1, -1):                               # each wave: outer edge, round end, inner edge, round end
            at = lambda rr, t: (cx + side * rr * math.cos(t), cy + rr * math.sin(t))
            cw, ccw = (1, 0) if side > 0 else (0, 1)
            d.append("M%.3f %.3f A%.3f %.3f 0 0 %d %.3f %.3f A%.3f %.3f 0 0 %d %.3f %.3f A%.3f %.3f 0 0 %d %.3f %.3f A%.3f %.3f 0 0 %d %.3f %.3f Z"
                     % (at(r + h, -a) + (r + h, r + h, cw) + at(r + h, a) + (h, h, cw) + at(r - h, a)
                        + (r - h, r - h, ccw) + at(r - h, -a) + (h, h, cw) + at(r + h, -a)))
    return " ".join(d)


def mark_box(small=False):
    """(width, height) of the sign in its own units"""
    w = 2 * SMALL_WAVES[-1] + SMALL_PEN if small else SIGN_W
    return w, sign_size(w, small=small)[0]


def mark_svg(ink, small=False):
    w, h = mark_box(small)
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %.3f %.3f" width="%.1f" height="%.1f">\n<title>Tap Deck</title>\n'
            '<path fill="%s" fill-rule="evenodd" d="%s"/>\n</svg>\n' % (w, h, w * 8, h * 8, ink, sign_path(w / 2, h / 2, w, small=small)))


def icon_svg(size=1024, sign=0.62, radius=0.0, ground=GROUND, ink=INK, small=False):
    """a square tile with the sign on it, `sign` of the tile's width; radius > 0 rounds the tile"""
    tile = '<rect width="%d" height="%d" rx="%.1f" fill="%s"/>\n' % (size, size, size * radius, ground) if ground else ""
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" height="%d">\n<title>Tap Deck</title>\n%s'
            '<path fill="%s" fill-rule="evenodd" d="%s"/>\n</svg>\n' % (size, size, size, size, tile, ink, sign_path(size / 2, size / 2, size * sign, small=small)))


def _png(svg, width, height=None, opaque=False):
    import cairosvg
    from PIL import Image
    im = Image.open(io.BytesIO(cairosvg.svg2png(bytestring=svg.encode(), output_width=width, output_height=height or width))).convert("RGBA")
    if opaque:                                     # iOS refuses icons with transparency
        flat = Image.new("RGB", im.size, GROUND)
        flat.paste(im, (0, 0), im)
        return flat
    return im


def _write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    if isinstance(data, str):
        open(path, "w", newline="\n").write(data)
    else:
        data.save(path)


SMALL_UNDER = 60          # px of sign width below which the two-wave drawing is used


def tile(px, sign=0.62, radius=0.0, ground=GROUND, opaque=False):
    """a square icon `px` wide, with the drawing that suits its size"""
    return _png(icon_svg(sign=sign, radius=radius, ground=ground, small=px * sign < SMALL_UNDER), px, opaque=opaque)


def write_all():
    out = lambda *p: os.path.join(HERE, *p)
    _write(out("tapdeck_mark.svg"), mark_svg(INK))
    _write(out("tapdeck_mark_ink.svg"), mark_svg(GROUND))
    _write(out("tapdeck_mark_small.svg"), mark_svg(INK, small=True))
    _write(out("tapdeck_mark_small_ink.svg"), mark_svg(GROUND, small=True))
    _write(out("tapdeck_icon.svg"), icon_svg())
    for scale, folder in ((1, ""), (2, "2.0x"), (3, "3.0x")):       # 200 px wide, with copies for sharp screens
        _write(out("png", folder, "tapdeck_mark.png"), _png(mark_svg(INK), 200 * scale, round(200 * scale * mark_box()[1] / mark_box()[0])))
    _write(out("png", "tapdeck_icon.png"), tile(1024, opaque=True))

    # ---- launcher icons, laid out as in the projects `flutter create` makes
    icons = lambda *p: os.path.join(ROOT, "app", "tool", "icons", *p)
    for name, px in (("mdpi", 48), ("hdpi", 72), ("xhdpi", 96), ("xxhdpi", 144), ("xxxhdpi", 192)):
        _write(icons("android", "mipmap-" + name, "ic_launcher.png"), tile(px, 0.62, 0.22))        # old launchers: a rounded tile
        # Android 8 and later mask the icon: the sign stays inside the circle of 66 in a canvas of 108 that is always shown
        _write(icons("android", "mipmap-" + name, "ic_launcher_foreground.png"), tile(px * 108 // 48, 0.42, ground=None))
    _write(icons("android", "mipmap-anydpi-v26", "ic_launcher.xml"),
           '<?xml version="1.0" encoding="utf-8"?>\n<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">\n'
           '    <background android:drawable="@color/ic_launcher_background"/>\n'
           '    <foreground android:drawable="@mipmap/ic_launcher_foreground"/>\n'
           '    <monochrome android:drawable="@mipmap/ic_launcher_foreground"/>\n</adaptive-icon>\n')
    _write(icons("android", "values", "ic_launcher_background.xml"),
           '<?xml version="1.0" encoding="utf-8"?>\n<resources>\n    <color name="ic_launcher_background">%s</color>\n</resources>\n' % GROUND)
    for pt, scales in ((20, (1, 2, 3)), (29, (1, 2, 3)), (40, (1, 2, 3)), (60, (2, 3)), (76, (1, 2)), (83.5, (2,)), (1024, (1,))):
        for s in scales:
            _write(icons("ios", "Icon-App-%sx%s@%dx.png" % (pt, pt, s)), tile(round(pt * s), opaque=True))     # full tile, no transparency
    _write(icons("web", "favicon.png"), tile(48, 0.7, 0.22))
    for px in (192, 512):
        _write(icons("web", "icons", "Icon-%d.png" % px), tile(px, 0.62, 0.22))
        _write(icons("web", "icons", "Icon-maskable-%d.png" % px), tile(px, 0.52))

    # ---- an overview, for the READMEs
    from PIL import Image
    W, H = 1600, 640
    sheet = Image.new("RGB", (W, H), GROUND)
    light = Image.new("RGB", (W // 2, H), "#F2F1EC")
    sheet.paste(light, (W // 2, 0))
    def put(im, cx, cy):
        sheet.paste(im, (int(cx - im.width / 2), int(cy - im.height / 2)), im if im.mode == "RGBA" else None)
    put(_png(mark_svg(INK), 440, round(440 * mark_box()[1] / mark_box()[0])), 400, 320)
    put(_png(mark_svg(GROUND), 260, round(260 * mark_box()[1] / mark_box()[0])), 990, 320)
    for px, x in ((192, 1300), (96, 1470), (48, 1555)):
        put(tile(px, 0.62, 0.22), x, 320)
    _write(out("png", "sheet.png"), sheet)
    print("sign %.1f wide, pen %.1f, thinnest part %.2f" % (SIGN_W, PEN, STEM))


if __name__ == "__main__":
    write_all()
