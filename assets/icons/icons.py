"""The icons for what a room plays when there is no cover: a line-in, the TV, the radio, a phone.

    python assets/icons/icons.py      # writes sheet.png, an overview

This file is the one place they are drawn. tools/mkfonts.py of each version bakes them into its fonts
as fontIcon, one glyph each from U+E100 on. The order is that of sonos::Icon in track.h.

They are our own drawings: thin lines with round ends and one weight, on a square of 48 units. AirPlay,
Bluetooth and Spotify have no icon of their own, as their signs are trademarks: what plays that way
comes from a phone, and that is what is shown.

The 3.5" versions have two more sets. STAGE is what else can stand in a cover's place there, from U+E180
on. KEYS are the signs on what is touched, from U+E200 on: small, so they are solid or have a heavier line.
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "logo"))

SIZE, PEN = 48, 2.0
FIRST = 0xE100
DOT = 'fill="#FFFFFF" stroke="none"'

ICONS = [  # name, drawing
    ("AMP",        # an amplifier: any line-in without a name that says more
     '<rect x="5" y="13" width="38" height="20" rx="3"/><path d="M11 33v3M37 33v3"/>'
     '<circle cx="33" cy="23" r="5"/><path d="M33 18v3.4"/><path d="M11 20h12M11 26h6"/>'),
    ("TURNTABLE",
     '<rect x="4" y="8" width="40" height="32" rx="3.5"/><circle cx="20" cy="24" r="12"/><circle cx="20" cy="24" r="4.2"/>'
     f'<circle cx="20" cy="24" r="1.3" {DOT}/><circle cx="38" cy="14" r="2.2"/><path d="M38 16.2v11.3l-5 6"/>'),
    ("DISC",
     '<circle cx="24" cy="24" r="18"/><circle cx="24" cy="24" r="5.5"/>'
     f'<circle cx="24" cy="24" r="1.3" {DOT}/><path d="M24 11.5a12.5 12.5 0 0 1 12.5 12.5M24 36.5a12.5 12.5 0 0 1-12.5-12.5"/>'),
    ("TV",
     '<rect x="4" y="9" width="40" height="25" rx="3"/><path d="M15 40h18"/>'),
    ("RADIO",
     '<rect x="5" y="17" width="38" height="23" rx="3.5"/><path d="M12 17L34 7"/><circle cx="16" cy="28.5" r="6"/>'
     '<path d="M28 24.5h9M28 28.5h9M28 32.5h5"/>'),
    ("COMPUTER",
     '<rect x="9" y="10" width="30" height="21" rx="2.5"/><path d="M4 37h40"/>'),
    ("PHONE",
     '<rect x="7" y="5" width="20" height="38" rx="4"/><path d="M14.5 37.5h5"/>'
     '<path d="M32.5 18.5a8 8 0 0 1 0 11M37 14a14.4 14.4 0 0 1 0 20"/>'),
]


SOLID = 'fill="#FFFFFF" stroke-width="3"'      # filled, its corners rounded by the pen

STAGE_FIRST, STAGE_PEN = 0xE180, 1.5
STAGE = [  # name, drawing. The waves are apart from the card, as they light up one after the other
    ("CARD", '<rect x="5" y="6.5" width="22" height="35" rx="3"/><path d="M6 28.5h20M9.5 33.5h9M9.5 37h5"/>'),
    ("WAVE1", '<path d="M32 18.8a8.4 8.4 0 0 1 0 10.4"/>'),
    ("WAVE2", '<path d="M36.6 14.6a15.2 15.2 0 0 1 0 18.8"/>'),
    ("WAVE3", '<path d="M41.2 10.4a22 22 0 0 1 0 27.2"/>'),
    ("CHECK", '<path d="M7.5 25.5l11 11 22-24" stroke-width="3.5"/>'),
    ("ALERT", f'<path d="M24 7v21" stroke-width="3.5"/><circle cx="24" cy="39" r="2.4" {DOT}/>'),
    ("WIFI", '<path d="M6.5 20a25 25 0 0 1 35 0M13 27a15.7 15.7 0 0 1 22 0M19.3 33.6a6.8 6.8 0 0 1 9.4 0"/>'
             f'<circle cx="24" cy="38.5" r="1.2" {DOT}/>'),
    ("PAD", '<path d="M15 14h18a10 10 0 0 1 9.8 8l1.6 8.4a4.9 4.9 0 0 1-8.6 4L31.5 30h-15l-4.3 4.4a4.9 4.9 0 0 1-8.6-4L5.2 22A10 10 0 0 1 15 14z"/>'
            f'<path d="M16 18.5v7M12.5 22h7"/><circle cx="30.5" cy="24" r="1" {DOT}/><circle cx="34.5" cy="20" r="1" {DOT}/>'),
]

KEYS_FIRST, KEYS_PEN = 0xE200, 3.4
KEYS = [
    ("PREVIOUS", f'<path d="M37 13L20.5 24L37 35z" {SOLID}/><path d="M11.5 12v24" stroke-width="4"/>'),
    ("PLAY", f'<path d="M17 12L37 24L17 36z" {SOLID}/>'),
    ("PAUSE", '<path d="M17 13v22M31 13v22" stroke-width="7"/>'),
    ("NEXT", f'<path d="M11 13L27.5 24L11 35z" {SOLID}/><path d="M36.5 12v24" stroke-width="4"/>'),
    ("STOP", f'<path d="M14 14h20v20h-20z" fill="#FFFFFF" stroke-width="5"/>'),
    ("MUSIC", f'<path d="M18 36V13L38 9V32"/><circle cx="13" cy="36" r="5"/><circle cx="33" cy="32" r="5"/>'),
    ("CLOSE", '<path d="M14 14l20 20M34 14l-20 20"/>'),
    ("CHECK", '<path d="M10 25l9 9 19-20"/>'),
    ("BACK", '<path d="M29 11L16 24l13 13"/>'),
    ("ON", '<path d="M19 11l13 13-13 13"/>'),
    ("SPEAKER", '<rect x="11" y="5" width="26" height="38" rx="5"/><circle cx="24" cy="29" r="6.5"/><circle cx="24" cy="14" r="1.2" fill="#FFFFFF"/>'),
    ("VOLUME", f'<path d="M7 19v10h7l10 8V11l-10 8z" stroke-linejoin="round"/><path d="M31.5 18.5a8 8 0 0 1 0 11M37 13a16 16 0 0 1 0 22"/>'),
    ("PAD", '<path d="M15 13h18a10 10 0 0 1 9.8 8l1.6 9a4.9 4.9 0 0 1-8.6 4L31.5 30h-15l-4.3 4a4.9 4.9 0 0 1-8.6-4L5.2 21A10 10 0 0 1 15 13z"/>'),
]


def svg(drawing, colour="#FFFFFF", pen=PEN):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {SIZE} {SIZE}" fill="none" stroke="{colour}" '
            f'stroke-width="{pen}" stroke-linecap="round" stroke-linejoin="round">{drawing}</svg>').replace("#FFFFFF", colour)


def alpha(drawing, px, pen=PEN):
    """How much of each pixel the drawing covers, on a square `px` wide."""
    import logo
    return logo._png(svg(drawing, pen=pen), px).getchannel("A")


def write_sheet():
    from PIL import Image
    px, gap = 144, 36
    rows = [(ICONS, PEN), (STAGE, STAGE_PEN), (KEYS[:7], KEYS_PEN), (KEYS[7:], KEYS_PEN)]
    sheet = Image.new("RGB", (max(len(r) for r, _ in rows) * (px + gap) + gap, len(rows) * (px + gap) + gap), "#30302D")
    for n, (row, pen) in enumerate(rows):
        for i, (_, drawing) in enumerate(row):
            sheet.paste("#FFFFFF", (gap + i * (px + gap), gap + n * (px + gap)), alpha(drawing, px, pen))
    sheet.save(os.path.join(HERE, "sheet.png"))


if __name__ == "__main__":
    write_sheet()
