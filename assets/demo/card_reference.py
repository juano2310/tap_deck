"""Reference render of the card artwork, front and back, at print size.
The Flutter app draws the same layout (app/lib/card/card_layout.dart holds the same numbers);
this script exists so the layout can be checked without building the app."""
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = os.path.join(HERE, "..", "fonts")
BLACK = (10, 10, 9), (242, 241, 236), (142, 141, 134), (42, 42, 39)      # ground, text, muted, line
WHITE = (255, 255, 255), (10, 10, 9), (86, 85, 79), (196, 195, 188)
BG, TEXT, MUTED, LINE = BLACK

def ground(inks):
    global BG, TEXT, MUTED, LINE
    BG, TEXT, MUTED, LINE = inks
CARD_W, CARD_H = 54.0, 85.6      # ISO ID-1, portrait
M = 4.0                          # side margin
FOOT_BASE = CARD_H - 4.6         # baseline of the bottom legend (stays above the 2.7 mm rail lip)
FOOT_RULE = CARD_H - 9.6

class Canvas:
    def __init__(self, dpi=600):
        self.k = dpi / 25.4
        self.im = Image.new("RGB", (round(CARD_W * self.k), round(CARD_H * self.k)), BG)
        self.d = ImageDraw.Draw(self.im)
    def font(self, name, em_mm):
        return ImageFont.truetype(os.path.join(FONTS, name), max(1, round(em_mm * self.k)))
    def width(self, f, s, track=0.0):
        return (sum(f.getlength(c) for c in s) + track * self.k * len(s)) / self.k
    def text(self, x, base, s, f, fill, track=0.0, max_w=None, right=False):
        if max_w is not None and self.width(f, s, track) > max_w:
            while s and self.width(f, s + "\u2026", track) > max_w:
                s = s[:-1]
            s = s.rstrip() + "\u2026"
        if right:
            x -= self.width(f, s, track) - track
        px = x * self.k
        for c in s:
            self.d.text((px, base * self.k), c, font=f, fill=fill, anchor="ls")
            px += f.getlength(c) + track * self.k
        return s
    def rule(self, y, x0=0.0, x1=CARD_W, t=0.12, fill=None):
        fill = fill or LINE
        self.d.rectangle((x0 * self.k, (y - t / 2) * self.k, x1 * self.k, (y + t / 2) * self.k), fill=fill)

def wrap(c, f, s, max_w, max_lines):
    words, lines, cur = s.split(), [], ""
    for w in words:
        t = (cur + " " + w).strip()
        if c.width(f, t) <= max_w or not cur:
            cur = t
        else:
            lines.append(cur); cur = w
    if cur: lines.append(cur)
    if len(lines) > max_lines:
        lines = lines[:max_lines - 1] + [" ".join(lines[max_lines - 1:])]
    return lines

def fmt(sec):
    return "%d:%02d" % (sec // 60, sec % 60)

def front(album, cover):
    c = Canvas()
    side = round(CARD_W * c.k)
    c.im.paste(cover.convert("RGB").resize((side, side), Image.LANCZOS), (0, 0))
    title = c.font("Inter-Medium.otf", 4.6)
    lines = wrap(c, title, album["title"], CARD_W - 2 * M, 2)
    y = CARD_W + 7.0
    for l in lines:
        c.text(M, y, l, title, TEXT, track=-0.07, max_w=CARD_W - 2 * M)
        y += 5.1
    c.text(M, y - 0.5, album["artist"], c.font("Inter-Regular.otf", 3.0), MUTED, max_w=CARD_W - 2 * M)
    c.rule(FOOT_RULE)
    lab = c.font("JetBrainsMono-Medium.ttf", 2.0)
    c.text(M, FOOT_BASE, album["service"].upper(), lab, TEXT, track=0.3)      # the app puts the service's logo file here when one is installed
    total = sum(t[1] for t in album["tracks"])
    c.text(CARD_W - M, FOOT_BASE, "%d TRACKS  %d MIN" % (len(album["tracks"]), round(total / 60)), lab, MUTED, track=0.3, right=True)
    return c.im

def described(c, album):
    """The back when the songs do not fit. Its text is made in app/lib/card/card_about.dart; here it is given."""
    lab, body, small = c.font("JetBrainsMono-Medium.ttf", 2.0), c.font("Inter-Regular.otf", 2.9), c.font("Inter-Regular.otf", 2.3)
    c.text(M, 6.4, "ABOUT", lab, MUTED, track=0.3)
    c.text(CARD_W - M, 6.4, "%d TRACKS" % len(album["tracks"]), lab, MUTED, track=0.3, right=True)
    c.rule(8.6)
    y = 8.6 + 5.4
    lines = wrap(c, body, album["about"], CARD_W - 2 * M, 8)
    for i, l in enumerate(lines):
        c.text(M, y + 4.2 * i, l, body, TEXT, max_w=CARD_W - 2 * M)
    y += 4.2 * (len(lines) - 1) + 7.4
    c.text(M, y, "Includes songs like:", body, MUTED)
    y += 6.0
    named = any(len(s) > 1 for s in album["best"])
    for s in album["best"][:5]:
        if y + (3.3 if named else 0) > FOOT_RULE - 2.4:
            break
        c.text(M, y, s[0], body, TEXT, max_w=CARD_W - 2 * M)
        if named:
            c.text(M, y + 3.3, s[1], small, MUTED, max_w=CARD_W - 2 * M)
        y += 7.6 if named else 5.0
    c.rule(FOOT_RULE)
    c.text(M, FOOT_BASE, (album["title"] + " / " + album["artist"]).upper(), lab, MUTED, track=0.3, max_w=CARD_W - 2 * M)
    return c.im

def back(album):
    c = Canvas()
    lab = c.font("JetBrainsMono-Medium.ttf", 2.0)
    tracks = album["tracks"]
    if len(tracks) > (24 if album.get("kind") == "playlist" else 40) or album.get("about"):
        return described(c, album)
    c.text(M, 6.4, "TRACKS", lab, MUTED, track=0.3)
    c.text(CARD_W - M, 6.4, fmt(sum(t[1] for t in tracks)), lab, MUTED, track=0.3, right=True)
    c.rule(8.6)
    top, bottom = 8.6, FOOT_RULE
    n = max(1, len(tracks))
    cols = 1 if n <= 24 else 2
    rows = (n + cols - 1) // cols
    pitch = min(4.7, (bottom - top) / rows)
    em = max(1.5, min(2.9 if cols == 1 else 2.1, pitch * 0.60))
    f = c.font("Inter-Regular.otf", em)
    num = c.font("JetBrainsMono-Medium.ttf", em * 0.72)
    colw = (CARD_W - 2 * M - (cols - 1) * 3.0) / cols
    for i, (name, sec) in enumerate(tracks):
        col, row = divmod(i, rows)
        x0 = M + col * (colw + 3.0)
        base = top + pitch * row + pitch * 0.5 + em * 0.36
        c.text(x0, base, "%02d" % (i + 1), num, MUTED, track=0.15)
        dur_w = 0.0
        if cols == 1 and sec:
            c.text(x0 + colw, base, fmt(sec), num, MUTED, right=True)
            dur_w = c.width(num, "00:00") + 1.2
        c.text(x0 + em * 2.1, base, name, f, TEXT, max_w=colw - em * 2.1 - dur_w)
        if pitch >= 3.3 and row < rows - 1:
            c.rule(top + pitch * (row + 1), x0 if cols > 1 else 0.0, x0 + colw if cols > 1 else CARD_W)
    c.rule(FOOT_RULE)
    c.text(M, FOOT_BASE, (album["title"] + " / " + album["artist"]).upper(), lab, MUTED, track=0.3, max_w=CARD_W - 2 * M)
    return c.im

DEMO = {"title": "Paper Rivers", "artist": "Low Tide Motel", "service": "Spotify", "tracks": [
    ("Glass Harbor", 221), ("Paper Rivers", 198), ("Salt Line", 243), ("Motel Sign, Flickering", 187), ("Undertow", 264),
    ("Kite Weather", 172), ("The Long Way to the Pier", 305), ("Low Tide", 211), ("Night Ferry", 236), ("Shoreline, Again", 289)]}

PLAYLIST = {"kind": "playlist", "title": "Ferry songs", "artist": "Harbor Master", "service": "Deezer", "tracks": [("", 200)] * 100,
    "about": "A playlist by Harbor Master with 100 songs from 74 artists, 5 h 33 min of music. Heard most: Low Tide Motel, The Night Pilots and Ada Quay.",
    "best": [("Night Ferry", "Low Tide Motel"), ("Lanterns", "The Night Pilots"), ("Harbor Lights, Slowly", "Ada Quay"),
             ("Undertow", "Low Tide Motel"), ("Last Boat Home", "Marrow & Finch")]}

if __name__ == "__main__":
    cover = Image.open(os.path.join(HERE, "cover.png"))
    front(DEMO, cover).save(os.path.join(HERE, "card_front.png"))
    back(DEMO).save(os.path.join(HERE, "card_back.png"))
    back(PLAYLIST).save(os.path.join(HERE, "card_back_about.png"))
    ground(WHITE)
    front(DEMO, cover).save(os.path.join(HERE, "card_front_white.png"))
    back(DEMO).save(os.path.join(HERE, "card_back_white.png"))
    ground(BLACK)
    long = dict(DEMO, title="An Album With A Much Longer Title Than Usual", tracks=[("Track number %d with a long name" % i, 150 + i * 7) for i in range(1, 27)])
    back(long).save(os.path.join(HERE, "card_back_26.png"))
    front(long, cover).save(os.path.join(HERE, "card_front_long.png"))
    f, b = Image.open(os.path.join(HERE, "card_front.png")), Image.open(os.path.join(HERE, "card_back.png"))
    s = Image.new("RGB", (f.width * 4 + 600, f.height + 240), (233, 232, 226))
    for i, im in enumerate((f, b, Image.open(os.path.join(HERE, "card_front_long.png")), Image.open(os.path.join(HERE, "card_back_26.png")))):
        s.paste(im, (120 + i * (f.width + 120), 120))
    s.resize((s.width // 3, s.height // 3), Image.LANCZOS).save(os.path.join(HERE, "..", "..", "docs", "img", "cards.png"))
    print("cards written", f.size)
