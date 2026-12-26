"""UV artwork for the face plate, in the form that printed on the Fox One case.

The face has three things on it: a label over the screen, the name under it, and the card zone
drawn like the NFC area on the Fox One case: corner marks round the place the card rests, the
reader's antenna as a faint ghost where it really is, the logo's tap sign (a ring with waves on both sides) in
the middle of it, and arrows running down to the ledge. The logo is drawn by assets/logo/logo.py.

    python artwork.py            # writes out/uv/ and the textures the renders use

What gets printed is one image, not vector shapes: xTool Studio lays white ink under an image but
not under vector shapes, so on black plastic vector text prints as nothing (that is what the Fox
One test prints showed). Files, all at true size (the page is the plate's outline):
  face_plate_uv_print.svg      the file to print on a BLACK plate: one page holding one image
  face_plate_uv.pdf            the same page as a PDF
  face_plate_uv_color.png      the same image on its own (its dpi tag gives the true size)
  face_plate_uv_white_ink.png  white-ink layer, for printers that cannot make their own
  face_plate_uv_vector.svg     the same artwork as filled shapes, for editing only
  face_plate_uv_guide.svg      the artwork with the plate's outline, window and holes over it, to check on screen
  face_plate_uv_white_plate_*  the same set in dark ink, for a WHITE plate
"""
import base64, io, math, os, sys
import numpy as np
from PIL import Image
from fontTools.ttLib import TTFont
from fontTools.pens.svgPathPen import SVGPathPen
from fontTools.pens.transformPen import TransformPen

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, "..", "..", "assets", "logo"))
import case as C
import logo as L

FONTS = os.path.join(HERE, "..", "..", "assets", "fonts")
W, H = C.PLATE_W, C.PLATE_H

# Inks: the bright one for words and the mark, the quiet one for numbers and lines, the faint one for the ghost
INKS = {"dark": dict(text="#F2F1EC", muted="#8E8D86", faint="#56554F"),      # on a black plate
        "light": dict(text="#1B1B19", muted="#77766F", faint="#C4C3BD")}     # on a white plate

# Sizes, mm. Type sizes are the font size; capitals come out about 0.73 of that tall.
LABEL_EM, LABEL_TRACK = 4.2, 0.4       # the two labels: capitals 3.1 mm (they were 1.7)
SMALL_EM, SMALL_TRACK = 3.2, 0.3       # the words inside the card zone: capitals 2.3 mm
NAME_EM, NAME_TRACK = 5.6, 1.1         # the name: capitals 4.1 mm (they were 2.2)
LABEL_RISE = 6.0                       # label baseline above the top edge of the screen and card
NAME_DROP = 10.6                       # name baseline below the bottom edge of the screen
LINE = 0.3                             # every line (0.25 was the thinnest that printed on the Fox One case)
MARK_LINE = 0.45                       # the arrows
BRACKET_OUT = 1.6                      # corner marks sit this far outside the card, so they frame a resting card
BRACKET_ARM = 7.0
COIL = (39.3, 37.0)                    # the PN532's antenna loop, which runs just inside the board's edge
COIL_TURNS, COIL_PITCH = 3, 1.1
SIGN_W, SIGN_PEN = 14.0, 0.6           # the tap sign in the middle: its width, and the pen it is drawn with
CLEAR = 0.8                            # the ghost keeps this far from everything else
DPI = 1200
MIN_CAP, MIN_LINE = 1.5, 0.25

_cache = {}


def font(name):
    if name not in _cache:
        f = TTFont(os.path.join(FONTS, name))
        _cache[name] = (f, f.getGlyphSet(), f.getBestCmap(), f["head"].unitsPerEm)
    return _cache[name]


def text_path(name, text, em_mm, x, y, track_mm=0.0):
    """outline of `text` with its baseline starting at (x, y); returns (path d, end x)"""
    f, gs, cmap, upm = font(name)
    s = em_mm / upm
    d = []
    for ch in text:
        g = cmap.get(ord(ch))
        if g is None:
            g = cmap.get(ord("?"))
        pen = SVGPathPen(gs)
        gs[g].draw(TransformPen(pen, (s, 0, 0, -s, x, y)))
        c = pen.getCommands()
        if c:
            d.append(c)
        x += gs[g].width * s + track_mm
    return " ".join(d), x


# ---- shapes: everything is a filled path, so the same list draws every file
def rect(x0, y0, x1, y1):
    return "M%.3f %.3f H%.3f V%.3f H%.3f Z" % (x0, y0, x1, y1, x0)


def rrect(x0, y0, x1, y1, r):
    if r <= 0:
        return rect(x0, y0, x1, y1)
    return ("M%.3f %.3f H%.3f A%.3f %.3f 0 0 1 %.3f %.3f V%.3f A%.3f %.3f 0 0 1 %.3f %.3f H%.3f A%.3f %.3f 0 0 1 %.3f %.3f V%.3f A%.3f %.3f 0 0 1 %.3f %.3f Z"
            % (x0 + r, y0, x1 - r, r, r, x1, y0 + r, y1 - r, r, r, x1 - r, y1, x0 + r, r, r, x0, y1 - r, y0 + r, r, r, x0 + r, y0))


def circle(cx, cy, r):
    return "M%.3f %.3f A%.3f %.3f 0 1 0 %.3f %.3f A%.3f %.3f 0 1 0 %.3f %.3f Z" % (cx - r, cy, r, r, cx + r, cy, r, r, cx - r, cy)


def plate_path():
    """the plate's outline as an SVG path (y down)"""
    a, b, bt = C.OUT_A, C.OUT_B, C.OUT_BT
    return ("M %.3f %.3f L %.3f %.3f A %.3f %.3f 0 0 0 %.3f %.3f L %.3f %.3f A %.3f %.3f 0 0 0 %.3f 0 "
            "L %.3f 0 A %.3f %.3f 0 0 0 0 %.3f L 0 %.3f A %.3f %.3f 0 0 0 %.3f %.3f Z"
            % (a, H, W - a, H, a, b, W, H - b, W, bt, a, bt, W - a, a, a, bt, bt, H - b, a, b, a, H))


def on_plate(x, y, inset):
    """is the point on the flat front of the plate, `inset` in from its edge?"""
    if not (inset <= x <= W - inset and inset <= y <= H - inset):
        return False
    a = C.OUT_A
    for cx in (a, W - a):
        for cy, b in ((C.OUT_BT, C.OUT_BT), (H - C.OUT_B, C.OUT_B)):
            in_corner = (x < a if cx == a else x > W - a) and (y < cy if cy == C.OUT_BT else y > cy)
            if in_corner and ((x - cx) / (a - inset)) ** 2 + ((y - cy) / (b - inset)) ** 2 > 1:
                return False
    return True


def build():
    """The artwork as a list of shapes: d, ink, box (x0, y0, x1, y1), what, and cap or line where it applies."""
    items = []

    def add(d, ink, box, what, **more):
        items.append(dict(d=d, ink=ink, box=box, what=what, **more))

    def text(name, s, em, x, y, track, ink, what, anchor="start"):
        _, x1 = text_path(name, s, em, 0, 0, track)
        w = x1 - track
        if anchor == "end":
            x -= w
        elif anchor == "middle":
            x -= w / 2
        d, _ = text_path(name, s, em, x, y, track)
        add(d, ink, (x, y - 0.73 * em, x + w, y), what + " text", cap=0.73 * em)
        return x + w

    def line(x0, y0, x1, y1, ink, what, t=LINE):
        if abs(y1 - y0) < 1e-9:
            add(rect(min(x0, x1), y0 - t / 2, max(x0, x1), y0 + t / 2), ink, (min(x0, x1), y0 - t / 2, max(x0, x1), y0 + t / 2), what, line=t)
        else:
            add(rect(x0 - t / 2, min(y0, y1), x0 + t / 2, max(y0, y1)), ink, (x0 - t / 2, min(y0, y1), x0 + t / 2, max(y0, y1)), what, line=t)

    def ring(x0, y0, x1, y1, r, ink, what, t=LINE):
        add(rrect(x0, y0, x1, y1, r) + " " + rrect(x0 + t, y0 + t, x1 - t, y1 - t, max(r - t, 0)), ink, (x0, y0, x1, y1), what, line=t, hollow=True)

    def circle_ring(cx, cy, r, ink, what, t=LINE):
        add(circle(cx, cy, r) + " " + circle(cx, cy, r - t), ink, (cx - r, cy - r, cx + r, cy + r), what, line=t, hollow=True)

    top = H - C.CARD_V1                                   # y of the top edge of the screen and of a resting card
    mono, mono_r, bold = "JetBrainsMono-Medium.ttf", "JetBrainsMono-Regular.ttf", "Inter-Bold.otf"

    # ---- the two labels and the name
    label_y = min(top, H - C.AA_V1) - LABEL_RISE           # both labels on one line, above the taller of the two
    for num, words, x0, limit in (("01", "NOW PLAYING", C.AA_U0, C.AA_U0 + C.AA_W), ("02", "TAP A CARD", C.CARD_U0, C.CARD_U0 + C.CARD_W)):
        x = text(mono, num, LABEL_EM, x0, label_y, LABEL_TRACK, "muted", "label " + num)
        x = text(mono, words, LABEL_EM, x + 0.6 * LABEL_EM, label_y, LABEL_TRACK, "text", "label " + words)
        assert x <= limit + 0.01, "%s is %.1f mm too wide for its zone" % (words, x - limit)
    # the name, with the logo's mark before it: as tall as the capitals, standing on their line.
    # Where mark and name together are wider than the screen above them, both are made a little smaller.
    mark_w, mark_h = L.mark_box(small=True)
    def lockup(em):
        cap = 0.73 * em
        _, x1 = text_path(bold, "TAP DECK", em, 0, 0, NAME_TRACK * em / NAME_EM)
        return cap, cap * mark_w / mark_h, 0.42 * em, x1 - NAME_TRACK * em / NAME_EM
    em = NAME_EM
    while sum(lockup(em)[1:]) > C.AA_W:
        em -= 0.02
    cap, mw, gap, _ = lockup(em)
    base = H - C.AA_V0 + NAME_DROP
    pen = L.sign_size(mw, small=True)[1]
    add(L.sign_path(C.AA_U0 + mw / 2, base - cap / 2, mw, small=True), "text", (C.AA_U0, base - cap, C.AA_U0 + mw, base), "mark before the name", line=pen, hollow=True)
    x = text(bold, "TAP DECK", em, C.AA_U0 + mw + gap, base, NAME_TRACK * em / NAME_EM, "text", "name")
    assert x <= C.AA_U0 + C.AA_W + 0.01, "the name is too wide"

    # ---- the card zone, like the NFC area on the Fox One case
    cx0, cx1 = C.CARD_U0, C.CARD_U0 + C.CARD_W
    ledge = H - (C.RAIL_V1 + C.RAIL_LIP)                  # y where the card ledge starts to cover the plate
    # corner marks: just outside the card at the top, and just above the ledge at the bottom
    for bx, dx in ((cx0 - BRACKET_OUT, 1), (cx1 + BRACKET_OUT, -1)):
        for by, dy in ((top - BRACKET_OUT, 1), (ledge - 1.2, -1)):
            line(bx, by, bx + dx * BRACKET_ARM, by, "muted", "corner mark")
            line(bx, by, bx, by + dy * BRACKET_ARM, "muted", "corner mark")
    # words in the top corners
    inset = 3.2
    text(mono, "NFC", SMALL_EM, cx0 + inset, top + inset + 0.73 * SMALL_EM, SMALL_TRACK, "muted", "zone NFC")
    text(mono_r, "13.56 MHz", SMALL_EM, cx1 - inset, top + inset + 0.73 * SMALL_EM, 0.0, "muted", "zone frequency", anchor="end")
    # the reader's antenna, as a ghost, where it really is behind the plate
    ax, ay = C.NFC_UC, H - C.NFC_VC
    for i in range(COIL_TURNS):
        k = i * COIL_PITCH
        ring(ax - COIL[0] / 2 + k, ay - COIL[1] / 2 + k, ax + COIL[0] / 2 - k, ay + COIL[1] / 2 - k, 2.2, "faint", "antenna ghost", t=MIN_LINE)
    inner = (ax - COIL[0] / 2 + k + MIN_LINE, ay - COIL[1] / 2 + k + MIN_LINE, ax + COIL[0] / 2 - k - MIN_LINE, ay + COIL[1] / 2 - k - MIN_LINE)
    # the logo's tap sign in the middle of the antenna, drawn with a lighter pen than on the logo's card.
    # No card is drawn round it: the card here is the one that gets put down
    sh = L.sign_size(SIGN_W, SIGN_PEN)[0]
    assert ax - SIGN_W / 2 - CLEAR >= inner[0] and ay - sh / 2 - CLEAR >= inner[1] and ay + sh / 2 + CLEAR <= inner[3], "the tap sign does not fit inside the antenna ghost"
    add(L.sign_path(ax, ay, SIGN_W, SIGN_PEN), "text", (ax - SIGN_W / 2, ay - sh / 2, ax + SIGN_W / 2, ay + sh / 2), "mark: tap sign", line=SIGN_PEN, hollow=True)
    # arrows from the antenna down to the ledge, brightening on the way
    aw, ah, pitch = 9.0, 3.2, 4.4
    a0 = ay + COIL[1] / 2 + 3.2
    for i, ink in enumerate(("faint", "muted", "text")):
        y = a0 + i * pitch
        tv = MARK_LINE / math.cos(math.atan2(ah, aw / 2))
        pts = [(ax - aw / 2, y), (ax, y + ah), (ax + aw / 2, y), (ax + aw / 2, y - tv), (ax, y + ah - tv), (ax - aw / 2, y - tv)]
        add("M" + " L".join("%.3f %.3f" % p for p in pts) + " Z", ink, (ax - aw / 2, y - tv, ax + aw / 2, y + ah), "arrow", line=MARK_LINE)
    assert a0 + 2 * pitch + ah <= ledge - 2.5, "the arrows run into the ledge"
    return items


def check(items):
    """The rules the Fox One prints taught: sizes that print, nothing on an edge or a hole, the ghost kept apart."""
    problems = []
    wm = C.WIN_MARGIN + 2.4                                # the window with its chamfer, and a little more
    window = (C.AA_U0 - wm, H - C.AA_V1 - wm, C.AA_U0 + C.AA_W + wm, H - C.AA_V0 + wm)
    ledge = (C.RAIL_U0 - 0.5, H - (C.RAIL_V1 + C.RAIL_LIP) - 0.5, C.RAIL_U1 + 0.5, H)
    hit = lambda a, b, gap=0.0: a[0] < b[2] + gap and b[0] < a[2] + gap and a[1] < b[3] + gap and b[1] < a[3] + gap
    for it in items:
        x0, y0, x1, y1 = it["box"]
        if not all(on_plate(x, y, 1.2) for x in (x0, x1) for y in (y0, y1)):
            problems.append("%s leaves the flat part of the plate" % it["what"])
        if hit(it["box"], window):
            problems.append("%s is on the screen window" % it["what"])
        if hit(it["box"], ledge):
            problems.append("%s is under the card ledge" % it["what"])
        if it.get("cap", 9) < MIN_CAP:
            problems.append("%s is under %.1f mm cap height" % (it["what"], MIN_CAP))
        if it.get("line", 9) < MIN_LINE - 1e-6:
            problems.append("%s is thinner than %.2f mm" % (it["what"], MIN_LINE))
    ghost = [it for it in items if it["ink"] == "faint" and it.get("hollow")]
    rest = [it for it in items if not (it["ink"] == "faint" and it.get("hollow"))]
    if ghost:
        out = (min(g["box"][0] for g in ghost), min(g["box"][1] for g in ghost), max(g["box"][2] for g in ghost), max(g["box"][3] for g in ghost))
        n = len(ghost) - 1
        k = n * COIL_PITCH + MIN_LINE
        inn = (out[0] + k, out[1] + k, out[2] - k, out[3] - k)
        for it in rest:
            b = it["box"]
            inside = b[0] >= inn[0] + CLEAR and b[1] >= inn[1] + CLEAR and b[2] <= inn[2] - CLEAR and b[3] <= inn[3] - CLEAR
            if not inside and hit(b, out, CLEAR):
                problems.append("%s is within %.1f mm of the antenna ghost" % (it["what"], CLEAR))
    texts = [it for it in items if it["what"].endswith("text")]
    for i, p in enumerate(texts):
        for q in texts[i + 1:]:
            if hit(p["box"], q["box"], 0.8) and abs(p["box"][3] - q["box"][3]) > 0.01:
                problems.append("%s crowds %s" % (p["what"], q["what"]))
    return problems


def vector_svg(items, ink="dark", guide=False):
    inks = INKS[ink]
    o = ['<svg xmlns="http://www.w3.org/2000/svg" width="%.3fmm" height="%.3fmm" viewBox="0 0 %.3f %.3f">' % (W, H, W, H),
         "<!-- Tap Deck face plate artwork as filled shapes, for editing only: print the _print.svg or the .pdf instead -->"]
    for it in items:
        o.append('<path d="%s" fill="%s"%s/>' % (it["d"], inks[it["ink"]], ' fill-rule="evenodd"' if it.get("hollow") else ""))
    if guide:
        g = 'fill="none" stroke="#FF00FF" stroke-width="0.1"'
        top = H - C.CARD_V1
        o.append('<path d="%s" %s/>' % (plate_path(), g))
        wm = C.WIN_MARGIN + 1.0
        o.append('<rect x="%.2f" y="%.2f" width="%.2f" height="%.2f" %s/>' % (C.AA_U0 - wm, H - C.AA_V1 - wm, C.AA_W + 2 * wm, C.AA_H + 2 * wm, g))
        for (u, v) in C.RAIL_SCREWS:
            o.append('<circle cx="%.2f" cy="%.2f" r="%.2f" %s/>' % (u, H - v, (C.RAIL_BOSS_D + 0.3) / 2, g))
        o.append('<rect x="%.2f" y="%.2f" width="%.2f" height="%.2f" %s/>' % (C.RAIL_U0, H - (C.RAIL_V1 + C.RAIL_LIP), C.RAIL_U1 - C.RAIL_U0, C.RAIL_FLOOR + C.RAIL_LIP, g))
        o.append('<rect x="%.2f" y="%.2f" width="%.2f" height="%.2f" rx="3.2" %s stroke-dasharray="1 1"/>' % (C.CARD_U0, top, C.CARD_W, C.CARD_H, g))
    o.append("</svg>")
    return "\n".join(o)


def page_svg(img):
    """a true-size page holding one image"""
    buf = io.BytesIO()
    img.save(buf, "PNG")
    uri = "data:image/png;base64," + base64.b64encode(buf.getvalue()).decode()
    return ('<svg xmlns="http://www.w3.org/2000/svg" width="%.3fmm" height="%.3fmm" viewBox="0 0 %.3f %.3f">\n'
            '<!-- Tap Deck face plate, true size: one image, %d x %d px, %d dpi. Origin: the plate\'s top left corner, seen from the front. Made by artwork.py -->\n'
            '<image x="0" y="0" width="%.3f" height="%.3f" preserveAspectRatio="none" href="%s"/>\n</svg>\n' % (W, H, W, H, img.width, img.height, DPI, W, H, uri))


def text_boxes(margin=1.2):
    """Areas of the plate that carry artwork, for the renders: (x0, x1, y0, y1) from the plate's top left."""
    items = build()
    groups = {"label 01": [], "label 02": [], "name": [], "zone": []}
    for it in items:
        w = it["what"]
        key = ("label 01" if w.startswith(("label 01", "label NOW")) else "label 02" if w.startswith(("label 02", "label TAP")) else "name" if w.startswith("name") else "zone")
        groups[key].append(it["box"])
    return [(min(b[0] for b in bs) - margin, max(b[2] for b in bs) + margin, min(b[1] for b in bs) - margin, max(b[3] for b in bs) + margin) for bs in groups.values()]


if __name__ == "__main__":
    import cairosvg
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "out", "uv")
    img_dir = os.path.join(HERE, "out", "img")
    os.makedirs(out, exist_ok=True)
    os.makedirs(img_dir, exist_ok=True)
    items = build()
    problems = check(items)
    PW, PH = int(round(W * DPI / 25.4)), int(round(H * DPI / 25.4))
    px = DPI / 25.4
    for ink, stem in (("dark", "face_plate_uv"), ("light", "face_plate_uv_white_plate")):
        svg = vector_svg(items, ink)
        open(os.path.join(out, stem + "_vector.svg"), "w").write(svg)
        png = cairosvg.svg2png(bytestring=svg.encode(), output_width=PW, output_height=PH)
        color = Image.open(io.BytesIO(png)).convert("RGBA")
        color.save(os.path.join(out, stem + "_color.png"), dpi=(DPI, DPI))
        page = page_svg(color)
        open(os.path.join(out, stem + "_print.svg"), "w").write(page)
        cairosvg.svg2pdf(bytestring=page.encode(), write_to=os.path.join(out, stem + ".pdf"))
        import re
        if re.findall(r"<(\w+)", page) != ["svg", "image"]:
            problems.append(stem + "_print.svg holds something other than the one image")
        alpha = np.asarray(color)[..., 3]
        if ink == "dark":                                  # white-ink layer: under everything that is not transparent
            on = np.where(alpha > 127, 255, 0).astype(np.uint8)
            Image.fromarray(np.dstack([on, on, on, on]), "RGBA").save(os.path.join(out, stem + "_white_ink.png"), dpi=(DPI, DPI))
            cover = (alpha > 127).mean() * 100
    open(os.path.join(out, "face_plate_uv_guide.svg"), "w").write(vector_svg(items, "dark", guide=True))
    # textures and previews for the renders
    k = 16
    cairosvg.svg2png(bytestring=vector_svg(items, "dark").encode(), write_to=os.path.join(img_dir, "face_art.png"), output_width=int(W * k), output_height=int(H * k))
    cairosvg.svg2png(bytestring=vector_svg(items, "light").encode(), write_to=os.path.join(img_dir, "face_art_light.png"), output_width=int(W * k), output_height=int(H * k))
    cairosvg.svg2png(bytestring=vector_svg(items, "dark", guide=True).encode(), write_to=os.path.join(img_dir, "face_art_guide.png"), output_width=int(W * k), output_height=int(H * k), background_color="#0A0A09")
    caps = [it["cap"] for it in items if "cap" in it]
    print("page %.1f x %.1f mm, one image %d x %d px at %d dpi; ink covers %.1f%% of the plate; %d shapes" % (W, H, PW, PH, DPI, cover, len(items)))
    print("lettering: capitals from %.1f to %.1f mm; lines from %.2f mm" % (min(caps), max(caps), min(it["line"] for it in items if "line" in it)))
    print("checks:", "clear" if not problems else "")
    for p in sorted(set(problems)):
        print("  PROBLEM:", p)
    sys.exit(1 if problems else 0)
