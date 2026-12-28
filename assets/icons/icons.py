"""The icons for what a room plays when there is no cover: a line-in, the TV, the radio, a phone.

    python assets/icons/icons.py      # writes sheet.png, an overview

This file is the one place they are drawn. tools/mkfonts.py of each version bakes them into its fonts
as fontIcon, one glyph each from U+E100 on. The order is that of sonos::Icon in track.h.

They are our own drawings: thin lines with round ends and one weight, on a square of 48 units. AirPlay,
Bluetooth and Spotify have no icon of their own, as their signs are trademarks: what plays that way
comes from a phone, and that is what is shown.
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


def svg(drawing, colour="#FFFFFF", pen=PEN):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {SIZE} {SIZE}" fill="none" stroke="{colour}" '
            f'stroke-width="{pen}" stroke-linecap="round" stroke-linejoin="round">{drawing}</svg>').replace("#FFFFFF", colour)


def alpha(drawing, px):
    """How much of each pixel the drawing covers, on a square `px` wide."""
    import logo
    return logo._png(svg(drawing), px).getchannel("A")


def write_sheet():
    from PIL import Image
    px, gap = 144, 36
    sheet = Image.new("RGB", (len(ICONS) * (px + gap) + gap, px + 2 * gap), "#30302D")
    for i, (_, drawing) in enumerate(ICONS):
        sheet.paste("#FFFFFF", (gap + i * (px + gap), gap), alpha(drawing, px))
    sheet.save(os.path.join(HERE, "sheet.png"))


if __name__ == "__main__":
    write_sheet()
