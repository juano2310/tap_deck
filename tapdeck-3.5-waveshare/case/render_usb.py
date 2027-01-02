"""Explanatory views: the USB-C socket (back, and a cut through the case), the plate going in, and the underside."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import case as C
import render as R

IMG = os.path.join(HERE, "out", "img")
os.makedirs(IMG, exist_ok=True)
GREY, DARK = (0.46, 0.46, 0.44), (0.105, 0.105, 0.10)
SILVER, ORANGE, BLUE = (0.78, 0.80, 0.83), (0.95, 0.45, 0.12), (0.12, 0.25, 0.45)

sx = C.socket_x()
f = (C.BODY_W / 2, C.BODY_D / 2, C.Z_TOP / 2)
back = [R.actor("body", DARK), R.actor("face_plate", (0.085, 0.085, 0.082)), R.actor("card_rail", (0.085, 0.085, 0.082)),
        R.actor("socket", SILVER, spec=0.6)]
R.render(os.path.join(IMG, "usb_back.png"), back, (f[0] - 170, f[1] + 400, f[2] + 120), (f[0], f[1], f[2] - 18), size=(1600, 1200))

cut = [R.actor("body_cut", GREY, ambient=0.45), R.actor("face_plate_cut", (0.30, 0.30, 0.29), ambient=0.45),
       R.actor("board", BLUE, ambient=0.55), R.actor("glass", (0.03, 0.03, 0.035), spec=0.8),
       R.actor("plug", SILVER, spec=0.6, ambient=0.5), R.actor("socket", SILVER, spec=0.6, ambient=0.5),
       R.actor("ribbon", ORANGE, ambient=0.6), R.actor("pn532", (0.65, 0.12, 0.10), ambient=0.5),
       R.actor("brackets", (0.30, 0.30, 0.29), ambient=0.45)]
c = (sx, C.BODY_D / 2, C.Z_TOP / 2 - 6)
R.render(os.path.join(IMG, "usb_section.png"), cut, (c[0] - 420, c[1] - 40, c[2] + 40), c, size=(1700, 1500), view_angle=17, ssao=False)

# the plate on its way in: tongue under the top of the frame, bottom still open
side = [R.actor("body", GREY, ambient=0.45), R.actor("face_plate_open", (0.26, 0.26, 0.25), ambient=0.45)]
R.render(os.path.join(IMG, "fit.png"), side, (f[0] - 430, f[1] - 170, f[2] + 60), (f[0], f[1] - 8, f[2] - 4), size=(1500, 1300), view_angle=20, ssao=False)

# underside: four push-in feet, two plate screws at the front, the socket clamp screw at the back
SHELL, FACE = (0.20, 0.20, 0.195), (0.30, 0.30, 0.29)
look = dict(ambient=0.55, diffuse=0.55)
under = [R.actor("body", SHELL, **look), R.actor("face_plate", FACE, **look), R.actor("feet", (0.86, 0.88, 0.87), ambient=0.6, diffuse=0.5, spec=0.5)]
R.render(os.path.join(IMG, "under.png"), under, (f[0] + 130, f[1] - 210, -430), (f[0], f[1] + 4, 0), size=(1500, 1150), view_angle=20, ssao=False)
