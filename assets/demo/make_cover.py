"""A made-up album cover for demos and tests (no real artwork is used anywhere in this project)."""
import math, os
from PIL import Image, ImageDraw, ImageFilter

def cover(size=1400):
    S = size * 2
    im = Image.new("RGB", (S, S), (222, 204, 170))
    d = ImageDraw.Draw(im)
    d.ellipse((S * 0.58, S * 0.10, S * 0.86, S * 0.38), fill=(226, 96, 48))
    bands = [((28, 58, 72), 0.50, 0.060, 0.0), ((44, 96, 104), 0.60, 0.052, 1.1), ((20, 36, 48), 0.70, 0.064, 2.3),
             ((180, 150, 110), 0.80, 0.040, 3.1), ((28, 58, 72), 0.89, 0.070, 4.0)]
    for col, base, amp, ph in bands:
        pts = []
        for i in range(0, 201):
            x = S * i / 200
            y = S * (base + amp * math.sin(i / 200 * math.tau * 1.25 + ph) + 0.018 * math.sin(i / 200 * math.tau * 3.1 + ph * 2))
            pts.append((x, y))
        d.polygon(pts + [(S, S), (0, S)], fill=col)
    d.rectangle((S * 0.08, S * 0.08, S * 0.085, S * 0.30), fill=(20, 36, 48))
    return im.resize((size, size), Image.LANCZOS)

if __name__ == "__main__":
    here = os.path.dirname(os.path.abspath(__file__))
    c = cover()
    c.save(os.path.join(here, "cover.jpg"), quality=90, subsampling=2)
    c.save(os.path.join(here, "cover.png"))
