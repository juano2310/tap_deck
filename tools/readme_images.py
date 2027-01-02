"""Makes the pictures in the README files that show the device, its parts or its screens, from the project's own sources.

    python3 tools/readme_images.py             # all of it, in this order:
    python3 tools/readme_images.py screens     # docs/img/screens.png of both versions, drawn by the firmware itself
    python3 tools/readme_images.py devices     # docs/img/hero.png, front.png and so on, and assets/logo/png/on_case.png
    python3 tools/readme_images.py parts       # the map of the parts, the socket, the plate going in, the underside
    python3 tools/readme_images.py knob        # docs/img/volume_knob.png

Run it after a change to the face plate's artwork, the case or the screens. Needs what tools/site_images.py needs,
and the case meshes and artwork (run case.py and artwork.py in the case folders first).
"""
import os, subprocess, sys
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
WORK = os.environ.get("README_WORK", "/tmp/readme")
DECKS = {os.path.join(ROOT, "tapdeck-3.5-waveshare"): ("hero.png", "hero_white.png", "front.png"),      # the pictures of each version
         os.path.join(ROOT, "tapdeck-3.5-lcdwiki"): ("hero.png", "hero_no_card.png", "front.png")}
DECK = next(iter(DECKS))
MADE = os.path.join(DECK, "case", "out", "img")
GROUND = (232, 231, 225)

SHEET = [["idle", "playing", "long2", "linein", "rooms", "menu"], ["write", "message_ok", "message_fail", "setup", "game_volume", "menu_use"]]


def ui(deck):
    """every screen of the firmware, drawn on the PC; returns the folder they are in"""
    out = os.path.join(WORK, os.path.basename(deck))
    os.makedirs(out, exist_ok=True)
    host = os.path.join(deck, "firmware", "host")
    subprocess.run(["make", "-s"], cwd=host, check=True)
    subprocess.run([os.path.join(host, "host"), "ui", out, os.path.join(ROOT, "assets", "demo", "cover.jpg")], check=True)
    subprocess.run(["make", "-s", "clean"], cwd=host, check=True)
    for f in os.listdir(out):
        if f.endswith(".ppm"):
            Image.open(os.path.join(out, f)).convert("RGB").save(os.path.join(out, f[:-4] + ".png"))
    return out


def save(im, name, deck=DECK):
    im.convert("RGB").save(os.path.join(deck, "docs", "img", name), optimize=True)


def screens(gap=30):
    for deck in DECKS:
        out = ui(deck)
        ims = [[Image.open(os.path.join(out, n + ".png")) for n in row] for row in SHEET]
        w, h = ims[0][0].size
        sheet = Image.new("RGB", (gap + (w + gap) * len(SHEET[0]), gap + (h + gap) * len(SHEET)), GROUND)
        for j, row in enumerate(ims):
            for i, im in enumerate(row):
                sheet.paste(im, (gap + i * (w + gap), gap + j * (h + gap)))
        save(sheet, "screens.png", deck)


def devices():
    for deck, pictures in DECKS.items():
        out = os.path.join(WORK, os.path.basename(deck))
        if not os.path.exists(os.path.join(out, "playing.png")):
            ui(deck)
        subprocess.run([sys.executable, "render.py", out], cwd=os.path.join(deck, "case"), check=True)
        for n in pictures:
            save(Image.open(os.path.join(deck, "case", "out", "img", n)), n, deck)
    # the plate with no card on it
    im = Image.open(os.path.join(MADE, "front_empty.png")).convert("RGB")
    k = 1100 / 1530
    im = im.resize((round(im.width * k), round(im.height * k)), Image.LANCZOS)
    x, y = (im.width - 1280) // 2, (im.height - 1100) // 2
    im.crop((x, y, x + 1280, y + 1100)).save(os.path.join(ROOT, "assets", "logo", "png", "on_case.png"), optimize=True)


def parts():
    for script in ("render_map.py", "render_usb.py", "render_section.py", "render_back.py"):
        subprocess.run([sys.executable, script], cwd=os.path.join(DECK, "case"), check=True)
    for made, name in (("parts_map.png", "parts.png"), ("top_section.png", "top.png"), ("fit.png", "fit.png"), ("under.png", "under.png")):
        save(Image.open(os.path.join(MADE, made)), name)
    # the cut through the socket, and the back, side by side
    cut, back = (Image.open(os.path.join(MADE, n)).convert("RGB") for n in ("usb_section.png", "usb_back.png"))
    h = 892
    cut, back = (im.resize((round(im.width * h / im.height), h), Image.LANCZOS) for im in (cut, back))
    both = Image.new("RGB", (cut.width + back.width, h), GROUND)
    both.paste(cut, (0, 0)); both.paste(back, (cut.width, 0))
    save(both, "usb.png")


def knob():
    import site_images
    path = site_images.work("render", "knob.png")
    site_images.knob_shot()
    save(Image.open(path).convert("RGB").resize((1200, 675), Image.LANCZOS), "volume_knob.png")


if __name__ == "__main__":
    sys.path.insert(0, HERE)
    for step in sys.argv[1:] or ("screens", "devices", "parts", "knob"):
        dict(screens=screens, devices=devices, parts=parts, knob=knob)[step]()
