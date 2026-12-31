"""Makes the pictures in the README files that show the device or its screens, from the project's own sources.

    python3 tools/readme_images.py             # all of it, in this order:
    python3 tools/readme_images.py screens     # docs/img/screens.png of each version, drawn by the firmware itself
    python3 tools/readme_images.py devices     # docs/img/hero.png, front.png and so on, and assets/logo/png/on_case.png
    python3 tools/readme_images.py knob        # the picture of the volume knob in tapdeck-2.8/docs/img

Run it after a change to the face plate's artwork, the case or the screens. Needs what tools/site_images.py needs,
and the case meshes and artwork (run case.py and artwork.py in each version's case folder first).
"""
import os, subprocess, sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
WORK = os.environ.get("README_WORK", "/tmp/readme")
VERSIONS = ("2.8", "3.5-lcdwiki", "3.5-waveshare")
GROUND = (232, 231, 225)

WIDE = [["idle", "playing", "long2", "linein", "rooms", "menu"], ["write", "message_ok", "message_fail", "setup", "game_volume", "menu_use"]]
SHEETS = {"2.8": (2, [["idle", "playing", "long2", "rooms", "write", "message_ok", "setup", "menu"]]),      # enlarged this much, rows
          "3.5-lcdwiki": (1, WIDE), "3.5-waveshare": (1, WIDE)}


def folder(version, *p):
    return os.path.join(ROOT, "tapdeck-" + version, *p)


def ui(version):
    """every screen of the firmware, drawn on the PC; returns the folder they are in"""
    out = os.path.join(WORK, version)
    os.makedirs(out, exist_ok=True)
    host = folder(version, "firmware", "host")
    subprocess.run(["make", "-s"], cwd=host, check=True)
    subprocess.run([os.path.join(host, "host"), "ui", out, os.path.join(ROOT, "assets", "demo", "cover.jpg")], check=True)
    subprocess.run(["make", "-s", "clean"], cwd=host, check=True)
    for f in os.listdir(out):
        if f.endswith(".ppm"):
            Image.open(os.path.join(out, f)).convert("RGB").save(os.path.join(out, f[:-4] + ".png"))
    return out


def screens(gap=30):
    for version, (k, rows) in SHEETS.items():
        out = ui(version)
        ims = [[Image.open(os.path.join(out, n + ".png")) for n in row] for row in rows]
        w, h = ims[0][0].width * k, ims[0][0].height * k
        sheet = Image.new("RGB", (gap + (w + gap) * len(rows[0]), gap + (h + gap) * len(rows)), GROUND)
        for j, row in enumerate(ims):
            for i, im in enumerate(row):
                sheet.paste(im.resize((w, h), Image.NEAREST), (gap + i * (w + gap), gap + j * (h + gap)))
        sheet.save(folder(version, "docs", "img", "screens.png"), optimize=True)
        print("screens", version, sheet.size)


def devices():
    for version in VERSIONS:
        out = os.path.join(WORK, version)
        if not os.path.exists(os.path.join(out, "playing.png")):
            ui(version)
        subprocess.run([sys.executable, "render.py", out], cwd=folder(version, "case"), check=True)
        have = os.listdir(folder(version, "docs", "img"))
        for n in ("hero.png", "hero_white.png", "hero_no_card.png", "front.png"):
            if n in have:
                Image.open(folder(version, "case", "out", "img", n)).convert("RGB").save(folder(version, "docs", "img", n), optimize=True)
    # the three plates side by side, with no card on them
    strip = Image.new("RGB", (2590, 740), GROUND)
    for i, version in enumerate(VERSIONS):
        im = Image.open(folder(version, "case", "out", "img", "front_empty.png")).convert("RGB")
        k = 740 / 1530
        im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
        x, y = (im.width - 860) // 2, (im.height - 740) // 2
        strip.paste(im.crop((x, y, x + 860, y + 740)), (5 + i * 860, 0))
    strip.save(os.path.join(ROOT, "assets", "logo", "png", "on_case.png"), optimize=True)


def knob():
    import site_images
    path = site_images.work("render", "knob.png")
    site_images.knob_shot()
    Image.open(path).convert("RGB").resize((1200, 675), Image.LANCZOS).save(folder("2.8", "docs", "img", "volume_knob.png"), optimize=True)


if __name__ == "__main__":
    sys.path.insert(0, HERE)
    for step in sys.argv[1:] or ("screens", "devices", "knob"):
        dict(screens=screens, devices=devices, knob=knob)[step]()
