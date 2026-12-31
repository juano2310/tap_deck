"""Makes every picture the web site uses, from the project's own sources, into site/img.

    python3 tools/site_images.py screens shots     # the firmware's idle screen; the renders; where things lie in them
    python3 tools/site_images.py encode            # sizes and formats for the web, and site/shots.json
    python3 tools/site_images.py knob              # the picture of the volume knob
    python3 tools/site_images.py fonts icons

The pictures show the device with nothing on it. The page lays the album on top: what the screen shows and
the card on the ledge are HTML, placed in perspective. `shots` renders each picture twice, once as it is
shown and once with the screen and the card in flat colours, and from the second works out where the two
lie and how much of them the window and the ledge leave visible. Those numbers go into site/shots.json.

Needs: make and a C++ compiler (the firmware's PC harness draws the screens), Pillow with AVIF and WebP,
VTK, CadQuery (for the body with the volume knob), and the case meshes (run case.py and artwork.py in each
version's case folder first). Should the drawing stop with "Illegal instruction", as Mesa's software
renderer does on some processors, set GALLIUM_OVERRIDE_CPU_CAPS=avx.
"""
import json, os, subprocess, sys
import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
sys.path.insert(0, HERE)

WORK = os.environ.get("SITE_WORK", "/tmp/site/work")
OUT = os.path.join(ROOT, "site", "img")
PLANE = 1000.0                     # the page works in a plane this wide laid over each picture
SCREEN = {"2.8": (480, 640), "3.5-lcdwiki": (480, 720), "3.5-waveshare": (480, 720)}   # the screen as the page draws it
CARD = (540, 856)                  # the card as the page draws it
TURNS = 6                          # pictures of the knob from one rib to the next: played round and round, it turns
STEPS = 18                         # pictures of the card on its way to the ledge


def way_down():
    """How a card is put down, in steps: (how much of the way from the viewer's hand is left, mm above its rest).
    It comes from the viewer's side, meets the plate a little over the ledge, then drops into the ledge."""
    out = []
    for i in range(STEPS + 1):
        t = i / STEPS
        if t < 0.7:
            out.append(((1 - t / 0.7) ** 3, 8.0))            # quick at first, slow as it meets the plate
        else:
            b = (t - 0.7) / 0.3
            out.append((0.0, 8.0 * (1 - b * b * (3 - 2 * b))))   # then the drop: slow, quick, slow
    return out


# name, version, finish, view, render size, lighting and camera, framing, widths on the web, quality.
# knob: the body with the volume knob. turns: the knob is also shown being turned; the width of the picture those frames are cut from.
# place: the picture shows a card being put down; where the hand starts, in mm towards the viewer, to the right, down
SHOTS = [
    dict(name="hero", version="3.5-waveshare", knob=True, turns=1440, view="hero", size=(2240, 1260), kw=dict(shift=(-0.36, 0.02), zoom=1.06, key=2.3, fill=2.0), widths=(960, 1440, 1920), q=58, place=(110, 50, 30)),
    dict(name="hero-tall", version="3.5-waveshare", knob=True, turns=1080, view="hero", size=(1200, 1500), kw=dict(shift=(0.0, -0.34), zoom=0.8, key=2.3, fill=2.0),
         frame=("fit", 9 / 8, 0.05), out=(1080, 960), widths=(640, 1080), q=58, place=(110, 50, 30)),
    dict(name="device", version="3.5-waveshare", knob=True, view="front", size=(2000, 1700), kw={}, frame=("crop", 0.012), widths=(800, 1200, 1800), q=60, place=(100, 40, 25)),
    dict(name="version-28", view="left", size=(1600, 1360), kw=dict(key=2.0, fill=1.8), frame=("fit", 8 / 7, 0.04, "versions"), widths=(480, 900), q=58),
    dict(name="version-35-lcdwiki", version="3.5-lcdwiki", view="left", size=(1600, 1360), kw=dict(key=2.0, fill=1.8),
         frame=("fit", 8 / 7, 0.04, "versions"), widths=(480, 900), q=58),
    dict(name="version-35-waveshare", version="3.5-waveshare", view="left", size=(1600, 1360), kw=dict(key=2.0, fill=1.8),
         frame=("fit", 8 / 7, 0.04, "versions"), widths=(480, 900), q=58),
    dict(name="case-white", version="3.5-waveshare", knob=True, finish="white", view="hero", size=(2240, 1260), kw=dict(zoom=1.15), frame=("fit", 16 / 9, 0.07), widths=(960, 1600), q=64),
]


def work(*p):
    path = os.path.join(WORK, *p)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    return path


# ---------------------------------------------------------------- the firmware's own idle screen
def screens():
    for version in ("2.8", "3.5-lcdwiki", "3.5-waveshare"):
        folder = os.path.join(ROOT, "tapdeck-" + version, "firmware", "host")
        subprocess.run(["make", "-s"], cwd=folder, check=True)
        path = work("screen", version + "-idle")
        subprocess.run([os.path.join(folder, "host"), "screen", path + ".ppm", "idle"], check=True)
        Image.open(path + ".ppm").convert("RGB").save(path + ".png")
        os.remove(path + ".ppm")
        subprocess.run(["make", "-s", "clean"], cwd=folder, check=True)
    print("idle screens drawn")


# ---------------------------------------------------------------- renders
def shots():
    import site_render
    flat = lambda rgb: Image.new("RGB", (8, 8), rgb)
    scenes = {}
    for sh in SHOTS:
        version, finish = sh.get("version", "2.8"), sh.get("finish", "black")
        which = (version, finish, sh.get("knob", False))
        s = scenes.get(which) or scenes.setdefault(which, site_render.Scene(*which))
        C = s.C
        idle = Image.open(work("screen", version + "-idle.png"))
        s.render(work("render", sh["name"] + ".png"), sh["view"], [s.screen(idle)], size=sh["size"], **sh["kw"])
        if "turns" in sh:
            import volume_knob
            for i in range(1, TURNS):
                s.turn_knob(i * 360 / volume_knob.RIBS / TURNS)
                s.render(work("render", "%s-turn%d.png" % (sh["name"], i)), sh["view"], [s.screen(idle)], size=sh["size"], **sh["kw"])
            s.turn_knob(0)
        w = -C.WIN_LAND + 0.06
        corners = dict(      # top left, top right, bottom right, bottom left, as fractions of the picture
            screen=[s.where(C.AA_U0, C.AA_V1, w), s.where(C.AA_U0 + C.AA_W, C.AA_V1, w), s.where(C.AA_U0 + C.AA_W, C.AA_V0, w), s.where(C.AA_U0, C.AA_V0, w)],
            card=[s.where(C.CARD_U0, C.CARD_V1, C.CARD_T), s.where(C.CARD_U0 + C.CARD_W, C.CARD_V1, C.CARD_T),
                  s.where(C.CARD_U0 + C.CARD_W, C.CARD_V0, C.CARD_T), s.where(C.CARD_U0, C.CARD_V0, C.CARD_T)])
        if "place" in sh:                                      # the card's four corners at each step of being put down
            towards, right, up = s.camera()
            near, side, low = sh["place"]                      # where the hand starts: mm towards the viewer, to the right, down
            start = towards * near + right * side - up * low
            rest = [np.array(C.to_device(u, v, C.CARD_T), float) for u, v in ((C.CARD_U0, C.CARD_V1), (C.CARD_U0 + C.CARD_W, C.CARD_V1),
                                                                             (C.CARD_U0 + C.CARD_W, C.CARD_V0), (C.CARD_U0, C.CARD_V0))]
            up_face = (rest[0] - rest[3]) / C.CARD_H
            corners["way"] = [dict(up=lift, off=left, card=[s.where_point(p + start * left + up_face * lift) for p in rest]) for left, lift in way_down()]
        s.render(work("render", sh["name"] + "-mask.png"), sh["view"], [s.screen(flat((255, 0, 255)))] + s.card(flat((0, 255, 0)), 1.0), size=sh["size"], **sh["kw"])
        json.dump(corners, open(work("render", sh["name"] + ".json"), "w"))
        print("rendered", sh["name"])


# ---------------------------------------------------------------- for the web
def save(im, name, widths, quality=62):
    os.makedirs(os.path.dirname(os.path.join(OUT, name)), exist_ok=True)
    for w in widths:
        r = im if w == im.width else im.resize((w, round(im.height * w / im.width)), Image.LANCZOS)
        stem = os.path.join(OUT, "%s-%d" % (name, w))
        r.save(stem + ".avif", quality=quality, speed=3)
        r.save(stem + ".webp", quality=quality + 14, method=6)


def bbox(im, tol=6):
    """the part of a render that is not ground"""
    a = np.asarray(im.convert("RGB")).astype(np.int16)
    m = np.abs(a - a[0, 0]).max(2) > tol
    ys, xs = np.where(m.any(1))[0], np.where(m.any(0))[0]
    return int(xs[0]), int(ys[0]), int(xs[-1]) + 1, int(ys[-1]) + 1


def frame(im, how, box=None):
    """the picture as the page shows it, and how a point of the render moves into it: (scale, shift x, shift y)"""
    if how is None:
        return im, (1.0, 0.0, 0.0)
    x0, y0, x1, y1 = box or bbox(im)
    if how[0] == "crop":                                   # cut close to the subject
        pad = round(how[1] * im.width)
        return im.crop((x0 - pad, y0 - pad, x1 + pad, y1 + pad)), (1.0, -(x0 - pad), -(y0 - pad))
    aspect, margin = how[1], how[2]                        # "fit": the subject centred in a frame of this shape
    H = max((y1 - y0) / (1 - 2 * margin), (x1 - x0) / (1 - 2 * margin) / aspect)
    W = H * aspect
    dx, dy = round(W / 2 - (x0 + x1) / 2), round(H / 2 - (y0 + y1) / 2)
    out = Image.new("RGB", (round(W), round(H)), im.getpixel((0, 0)))
    out.paste(im, (dx, dy))
    return out, (1.0, dx, dy)


def homography(src, dst):
    """the 3 x 3 matrix that takes the four points src to the four points dst"""
    A, b = [], []
    for (x, y), (X, Y) in zip(src, dst):
        A += [[x, y, 1, 0, 0, 0, -X * x, -X * y], [0, 0, 0, x, y, 1, -Y * x, -Y * y]]
        b += [X, Y]
    h = np.linalg.solve(np.array(A, float), np.array(b, float))
    return np.append(h, 1.0).reshape(3, 3)


def css_matrix(H):
    (a, b, c), (d, e, f), (g, h, _) = H
    return "matrix3d(" + ",".join("%.7g" % v for v in (a, d, 0, g, b, e, 0, h, 0, 0, 1, 0, c, f, 0, 1)) + ")"


def layer(points, mask, size, to_plane):
    """where a flat thing of `size` lies in the plane over the picture, and how much of it can be seen"""
    w, h = size
    H = homography([(0, 0), (w, 0), (w, h), (0, h)], [to_plane(p) for p in points])
    ys, xs = np.nonzero(mask)
    pts = np.array([to_plane((x, y)) + (1.0,) for x, y in zip(xs[::7], ys[::7])]).T          # what the render shows of it
    back = np.linalg.inv(H) @ pts
    lx, ly = back[0] / back[2], back[1] / back[2]
    x0, x1 = np.percentile(lx, [0.3, 99.7])
    y0, y1 = np.percentile(ly, [0.3, 99.7])
    tidy = lambda v: 0.0 if v < 4 else round(float(v), 1)           # an edge the render only softened is not cut
    cut = [tidy(y0), tidy(w - x1), tidy(h - y1), tidy(x0)]              # top, right, bottom, left
    return dict(size=[w, h], matrix=css_matrix(H), cut=cut)


def turning(sh, still, how):
    """The frames of the knob being turned, side by side in one picture, and where they lie in the plane."""
    frames = [still] + [Image.open(work("render", "%s-turn%d.png" % (sh["name"], i))).convert("RGB") for i in range(1, TURNS)]
    a = [np.asarray(f).astype(np.int16) for f in frames]
    moved = np.max([np.abs(b - a[0]).max(2) for b in a[1:]], 0) > 5
    ys, xs = np.where(moved.sum(1) > 2)[0], np.where(moved.sum(0) > 2)[0]
    box = [int(xs[0]) - 6, int(ys[0]) - 6, int(xs[-1]) + 7, int(ys[-1]) + 7]
    im, (_, dx, dy) = frame(still, how)
    k = sh["turns"] / im.width
    w, h = round((box[2] - box[0]) * k), round((box[3] - box[1]) * k)
    strip = Image.new("RGB", (w * TURNS, h))
    for i, f in enumerate(frames):
        strip.paste(f.crop(box).resize((w, h), Image.LANCZOS), (i * w, 0))
    strip.save(os.path.join(OUT, sh["name"] + "-knob.avif"), quality=62, speed=3)
    strip.save(os.path.join(OUT, sh["name"] + "-knob.webp"), quality=80, method=6)
    p = PLANE / im.width
    return dict(at=[round((box[0] + dx) * p, 2), round((box[1] + dy) * p, 2)], size=[round((box[2] - box[0]) * p, 2), round((box[3] - box[1]) * p, 2)], frames=TURNS)


def encode():
    for old in os.listdir(OUT):                                                # pictures of an earlier site
        if os.path.isfile(os.path.join(OUT, old)) and old != "og.jpg" and not old.startswith(("case-back", "case-knob", "game-cards")):
            os.remove(os.path.join(OUT, old))
    R = lambda n: Image.open(work("render", n)).convert("RGB")
    raw = {sh["name"]: R(sh["name"] + ".png") for sh in SHOTS}
    groups = {}
    for sh in SHOTS:                                                           # pictures to compare are cut the same way
        how = sh.get("frame")
        if how and len(how) > 3:
            b = bbox(raw[sh["name"]])
            g = groups.get(how[3], b)
            groups[how[3]] = (min(g[0], b[0]), min(g[1], b[1]), max(g[2], b[2]), max(g[3], b[3]))
    out = {}
    for sh in SHOTS:
        name, how = sh["name"], sh.get("frame")
        im, (k, dx, dy) = frame(raw[name], how, groups.get(how[3]) if how and len(how) > 3 else None)
        if "out" in sh:
            k = sh["out"][0] / im.width
            im = im.resize(sh["out"], Image.LANCZOS)
        save(im, name, sh["widths"], sh["q"])
        W, Hh = raw[name].size
        unit = PLANE / im.width
        to_plane = lambda p, W=W, Hh=Hh, k=k, dx=dx, dy=dy, unit=unit: ((p[0] + dx) * k * unit, (p[1] + dy) * k * unit)
        corners = json.load(open(work("render", name + ".json")))
        px = lambda pts: [(x * W, y * Hh) for x, y in pts]
        m = np.asarray(R(name + "-mask.png")).astype(np.int16)
        screen_mask = (m[..., 0] > 170) & (m[..., 1] < 90) & (m[..., 2] > 170)
        card_mask = (m[..., 1] > 170) & (m[..., 0] < 90) & (m[..., 2] < 90)
        version = sh.get("version", "2.8")
        out[name] = dict(ratio=[im.width, im.height], kind="28" if version == "2.8" else "35", light=sh.get("finish") == "white",
                         screen=layer(px(corners["screen"]), screen_mask, SCREEN[version], to_plane),
                         card=layer(px(corners["card"]), card_mask, CARD, to_plane))
        if "way" in corners:                                   # each step: where the card lies, and how much of its foot the ledge hides by then
            rect = [(0, 0), (CARD[0], 0), (CARD[0], CARD[1]), (0, CARD[1])]
            hidden = out[name]["card"]["cut"][2]
            out[name]["card"]["way"] = [dict(m=css_matrix(homography(rect, [to_plane(p) for p in px(step["card"])])),
                                             cut=round(max(0.0, hidden - step["up"] * CARD[1] / 85.6), 1) if step["off"] == 0 else 0.0)
                                        for step in corners["way"]]
        if "turns" in sh:
            out[name]["knob"] = turning(sh, raw[name], how)
        print("%-22s %4d x %-4d  screen cut %s  card cut %s" % (name, im.width, im.height, out[name]["screen"]["cut"], out[name]["card"]["cut"]))
    json.dump(out, open(os.path.join(ROOT, "site", "shots.json"), "w", newline="\n"), indent=1)
    if os.path.exists(work("render", "back.png")):
        im, _ = frame(R("back.png"), ("fit", 16 / 9, 0.09))
        save(im, "case-back", (960, 1600), quality=60)
    total = sum(os.path.getsize(os.path.join(d, f)) for d, _, fs in os.walk(OUT) for f in fs)
    print("site/img: %d files, %.1f MB" % (sum(len(fs) for _, _, fs in os.walk(OUT)), total / 1e6))


def knob_shot():
    """the device with the volume knob, while it is turned: the firmware's own volume screen, and the demo album"""
    import site_render
    demo = os.path.join(ROOT, "assets", "demo")
    folder = os.path.join(ROOT, "tapdeck-3.5-waveshare", "firmware", "host")
    subprocess.run(["make", "-s"], cwd=folder, check=True)
    path = work("screen", "volume.ppm")
    subprocess.run([os.path.join(folder, "host"), "screen", path, "volume", os.path.join(demo, "cover.jpg"), "Harbour Lights", "Demo", "Demo", "80", "230"], check=True)
    subprocess.run(["make", "-s", "clean"], cwd=folder, check=True)
    s = site_render.Scene("3.5-waveshare", "black", True)
    C = s.C
    f = (C.BODY_W / 2 + 8, C.BODY_D / 2 - 6, C.Z_TOP / 2 - 2)
    s.render(work("render", "knob.png"), dict(pos=(f[0] + 330, f[1] - 370, f[2] + 190), focal=f, angle=21),
             [s.screen(Image.open(path))] + s.card(Image.open(os.path.join(demo, "card_front.png"))), size=(2240, 1260), zoom=1.18, key=1.0, fill=1.1)


def knob():
    knob_shot()
    save(Image.open(work("render", "knob.png")).convert("RGB"), "case-knob", (960, 1600), quality=62)


def back():
    """the case from behind (no album in this one)"""
    import site_render
    s = site_render.Scene("2.8", "black")
    s.render(work("render", "back.png"), "back", [], size=(2240, 1260), zoom=1.1, key=1.0, fill=5.0)


def fonts():
    """the two typefaces as small web fonts: the letters a page in English needs, and the arrows the design uses"""
    from fontTools import subset
    keep = "U+0020-007E,U+00A0-00FF,U+0131,U+0152,U+0153,U+2013,U+2014,U+2018,U+2019,U+201C,U+201D,U+2026,U+2039,U+203A,U+2190-2193,U+00D7"
    out = os.path.join(ROOT, "site", "fonts")
    os.makedirs(out, exist_ok=True)
    for src, name in (("Inter-Regular.otf", "inter-regular"), ("Inter-Medium.otf", "inter-medium"), ("Inter-Bold.otf", "inter-bold"),
                      ("JetBrainsMono-Regular.ttf", "jetbrains-mono-regular"), ("JetBrainsMono-Medium.ttf", "jetbrains-mono-medium")):
        subset.main([os.path.join(ROOT, "assets", "fonts", src), "--unicodes=" + keep, "--flavor=woff2", "--layout-features=kern,liga,calt,tnum,case",
                     "--output-file=" + os.path.join(out, name + ".woff2")])
        print(name, os.path.getsize(os.path.join(out, name + ".woff2")))


def icons():
    """the site's own icons and the picture links show when the page is shared"""
    import shutil
    from PIL import ImageDraw, ImageFont
    site = os.path.join(ROOT, "site")
    shutil.copyfile(os.path.join(ROOT, "assets", "logo", "tapdeck_icon.svg"), os.path.join(site, "favicon.svg"))
    shutil.copyfile(os.path.join(ROOT, "app", "tool", "icons", "web", "favicon.png"), os.path.join(site, "favicon.png"))
    shutil.copyfile(os.path.join(ROOT, "app", "tool", "icons", "ios", "Icon-App-60x60@3x.png"), os.path.join(site, "apple-touch-icon.png"))
    # the share picture: the device at the right, the name and the headline at the left
    hero = Image.open(work("render", "hero.png")).convert("RGB")
    dev = hero.crop(bbox(hero))
    h = 548
    dev = dev.resize((round(dev.width * h / dev.height), h), Image.LANCZOS)
    im = Image.new("RGB", (1200, 630), hero.getpixel((0, 0)))
    im.paste(dev, (1200 - 44 - dev.width, (630 - h) // 2))
    d = ImageDraw.Draw(im)
    f = lambda n, px: ImageFont.truetype(os.path.join(ROOT, "assets", "fonts", n), px)
    x = 64
    for letter in "TAP DECK":                                   # the wordmark: bold capitals, spaced
        d.text((x, 60), letter, font=f("Inter-Bold.otf", 24), fill=(242, 241, 236))
        x += d.textlength(letter, font=f("Inter-Bold.otf", 24)) + 5.2
    d.text((60, 392), "Albums you", font=f("Inter-Medium.otf", 78), fill=(242, 241, 236))
    d.text((60, 472), "can hold.", font=f("Inter-Medium.otf", 78), fill=(242, 241, 236))
    im.save(os.path.join(site, "img", "og.jpg"), quality=86, optimize=True, progressive=True)
    print("icons and share picture written")


if __name__ == "__main__":
    for step in sys.argv[1:] or ["screens", "shots", "encode"]:
        globals()[step]()
