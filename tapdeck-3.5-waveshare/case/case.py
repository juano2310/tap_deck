"""Tap Deck case - parametric CadQuery model, for the Waveshare ESP32-S3-Touch-LCD-3.5.

Body, face plate, card ledge and the two small brackets that hold the display. volume_knob.py makes the body with a
volume knob out of this one.

Parts
  body        wedge shell with rounded corners, prints standing on its floor, no supports
  face_plate  flat panel, prints front face down, takes the UV artwork. No screws show on it:
              a row of teeth along its top edge hooks under the frame, and two screws come up
              through the base into blocks on its back

The body prints standing up, so the frame above the opening hangs over empty space. Two things
make that printable without support. Inside, a roof runs up from the back wall at 45 degrees to
the top edge of the opening, so the frame always has a layer under it. And the groove for the
plate's teeth is a row of short pockets, not one long slot, so the frame in front of it only has
to bridge one pocket at a time.
  card_rail   ledge the card rests in, prints front face down, fitted after UV printing

Frames
  plate frame (u, v, w): u to the right, v up the slope, w out of the front. Front surface is w = 0.
  device frame (X, Y, Z): X width, Y depth front to back, Z up.

Run:  python3 case.py            -> out/*.stl, out/*.step, prints the fit report
"""
import math
import os
import sys

import cadquery as cq

# ---------------------------------------------------------------- parameters (mm)
TILT = 50.0            # face angle from the desk
TOE = 12.0             # vertical front edge under the face
TOP_FLAT = 16.0        # depth of the top, behind the face. It rolls over into the back with
                       # CORNER_R, so it has to be at least that plus a little
WALL = 3.0             # side, top, back walls and the visible frame around the plate
FLOOR = 2.4
GAP = 0.2              # plate to frame, per side
LEDGE = 2.0            # how far the frame reaches behind the plate edge
LEDGE_T = 2.4          # thickness of that ledge

PLATE_T = 3.0
MARGIN = 16.0          # card to right edge
TOP_MARGIN = 22.0      # sets the height of the plate. The card sits a little higher: see CARD_V1

# Waveshare ESP32-S3-Touch-LCD-3.5, from the maker's drawing and 3D model
# (github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5, hardware/mechanical).
# The glass is larger than the board and there are no holes to screw through from the front: the
# module has four M2 posts on its back. Two brackets join those posts to the face plate.
GLASS_W, GLASS_H, GLASS_T, GLASS_R = 61.0, 92.44, 1.10, 6.0
AA_W, AA_H = 48.96, 73.44                     # lit area, in the middle of the glass
AA_SIDE, AA_TOP, AA_BOTTOM = 6.02, 9.50, 9.50
LCD_BOX = (54.54, -43.92, 39.01, 5.9)         # display behind the glass: width, bottom and top from the middle, depth from the front
PCB_W, PCB_H, PCB_T = 54.5, 78.0, 1.6         # its front is 5.9 behind the front of the glass
POST_X, POST_Y, POST_END = 24.25, 36.0, 11.5  # M2 posts from the middle; how far back they end from the front of the glass
HEADER = (-26.3, -19.6, -20.7, 20.7, 12.6)    # the 2 x 16 pin header: x, y, depth
USB_MOUTH = -40.0                             # where the USB-C port opens, from the middle
WIN_MARGIN = 0.5                 # window is this much larger than the lit area
GLASS_TOP_V = 109.6              # top of the glass on the plate: bracket posts go above and below it
BRACKET_T = 2.4
BRACKET_X, BRACKET_Y = 13.0, 49.72            # its two plate screws, from the middle of the module
BASE_AA_W = 43.2                 # sets the width of the plate and the body, and the card's place on them
WIN_LAND = 1.6                   # plate thickness left at the window
GLASS_CLEAR = 0.4
GLASS_SLACK = 0.12

# Card (ID-1) and its rail
CARD_W, CARD_H, CARD_T = 54.0, 85.6, 0.84
RAIL_PLAY = 0.5        # side play per side
RAIL_FLOOR = 6.0       # rail height under the card
RAIL_LIP = 2.7         # how much of the card's bottom edge the lip covers
RAIL_SLOT = 1.7        # slot the card drops into
RAIL_LIP_T = 1.5
RAIL_END = 1.5
RAIL_BOSS_D = 6.0

# PN532 V3 / V4 module (red 42.7 x 40.4 board)
NFC_W, NFC_H, NFC_T = 42.7, 40.4, 1.6
NFC_PAD = 2.6          # module stands off the plate by this much: room for solder joints, and thread for its screws
NFC_HOLE = 7.3         # its two M3 holes: this far from both edges, on one diagonal (measured on the seller's photo, +-0.3)
RAIL_SEAT = 2.0        # built-in washer on the back of the plate for each card ledge screw

# Shape
CORNER_R = 14.0        # one radius for every big curve: the four upright corners seen from above,
                       # the two top corners seen from the front, and the top rolling into the back
EDGE_R = 2.0           # small rounding of the edge that runs round the face
BASE_CHAMFER = 0.6

# Face plate fixing, hidden: tongue at the top, two M3 x 12 countersunk screws from underneath
TONGUE = 1.6           # how far the bevelled tongue reaches past the plate's top edge
TONGUE_ROOT = 1.4      # depth below the front where the tongue starts
LIP_T = 1.3            # thickness of the frame that covers the tongue
TOOTH_W = 6.0           # the tongue is a row of teeth this wide ...
TOOTH_PITCH = 12.0      # ... this far apart, so the frame over each pocket bridges 7 mm, not 109
TOOTH_N = 9
ROOF_SLOPE = 45.0      # the roof under the frame rises from the back wall at this angle
FIX_IN = 12.2          # screw block centre from each side of the plate
FIX_V = (4.0, 16.0)    # block, along the slope from the plate's bottom edge
FIX_W = 10.0           # block width
FIX_DEPTH = 20.0       # how far the block stands behind the front
FIX_SEAT = 9.0         # height above the desk where block and post meet
FIX_HEAD = 3.0         # the screw head sits this deep in the base
FIX_SCREW = 12.0       # screw length

PILOT = 2.5            # M3 into plastic
LEAD = 0.7             # every hole a screw cuts its thread in opens with a cone this deep, which centres the screw as it starts
CLEAR = 3.4            # M3 clearance
CSK_D = 6.6

# Feet: clear push-in silicone feet, the "5 mm" size, the same ones as on the screw dispenser.
# The stem goes right through the base and its barbs catch on the inside.
FOOT_HOLE = 5.0                       # stem hole. If your printer wants another size, change it here
FOOT_BASE = 3.0                       # base thickness at each foot (the floor is padded up to this)
FOOT_HEAD_D, FOOT_HEAD_H, FOOT_STEM = 8.5, 3.0, 7.5
FOOT_IN = 16.0                        # back pair: centre from each side and from the back
FOOT_FRONT_IN, FOOT_FRONT = 16.0, 8.5 # front pair: centre from each side, and from the front edge.
                                      # They sit right at the front, ahead of the two plate screws

# USB-C ribbon extension, the one used on Open Clock: a 90-degree plug on the board's port,
# a flat ribbon, and a female "Type-C through" socket that comes out of the back.
# These are the sizes the Open Clock case was modelled with (estimated from photos there).
COUPLER_W, COUPLER_H, COUPLER_CLEAR = 12.5, 6.8, 0.35   # socket barrel across, clearance per side
SOCKET_LEN = 25.0        # length of the tunnel holding the barrel, from the back face inwards
SOCKET_ROOF = 2.4        # plastic over the tunnel
CLAMP_LEN = 6.0          # clamp screw M3 x 6, up through the base into the tunnel, as on Open Clock
CLAMP_HEAD_D, CLAMP_HEAD_DEPTH = 6.2, 3.2   # recess for its pan head in the base
CLAMP_IN = 10.0          # how far in from the back face it sits (the barrel must reach past this)
SOCKET_SIDE = 5.0        # plastic each side of it
SOCKET_X = 32.055        # the board's port is 9 mm further right.
                         # A number puts it that many mm from the left side (BODY_W / 2 centres it).
PLUG_HEAD = (11.0, 6.5, 20.0)   # plug head: width, reach out of the port, how far it stands off the board
PLUG_ROOM = (14.0, 8.5, 24.0)   # the room Open Clock's pocket leaves around it
RIBBON_W, RIBBON_T = 10.0, 0.6
RIBBON_R = 5.0           # gentlest bend the ribbon is asked to make
RIBBON_LENGTHS = (75.0, 100.0, 150.0)   # free ribbon between plug head and socket that the fit is checked for (5 cm is too short here)

# ---------------------------------------------------------------- derived
A = math.radians(TILT)
CA, SA = math.cos(A), math.sin(A)

PLATE_W = MARGIN + BASE_AA_W + MARGIN + CARD_W + MARGIN            # 145.2
AA_U0 = (MARGIN + BASE_AA_W + MARGIN - AA_W) / 2      # 13.1: centred in the space left of the card
AA_V1 = None  # set below
CARD_U0 = MARGIN + BASE_AA_W + MARGIN
RAIL_FLOOR_V1 = None

BOTTOM_MARGIN = 6.1
PLATE_H = BOTTOM_MARGIN + RAIL_FLOOR + 0.3 + CARD_H + TOP_MARGIN   # 120.0
AA_V1 = GLASS_TOP_V - AA_TOP
AA_V0 = AA_V1 - AA_H
CARD_V1 = AA_V1                    # the top of a resting card is level with the top of the screen image.
                                   # The screen cannot come down to the card (its USB plug needs the room under it),
                                   # so the card ledge and the reader sit this much above the plate's lower margin:
CARD_RAISE = CARD_V1 - (PLATE_H - TOP_MARGIN)
CARD_V0 = CARD_V1 - CARD_H
RAIL_V0 = BOTTOM_MARGIN + CARD_RAISE
RAIL_V1 = RAIL_V0 + RAIL_FLOOR

GLASS_U0 = AA_U0 - AA_SIDE
GLASS_V1 = AA_V1 + AA_TOP
GLASS_V0 = GLASS_V1 - GLASS_H
MOD_U, MOD_V = GLASS_U0 + GLASS_W / 2, GLASS_V0 + GLASS_H / 2      # middle of the module
GLASS_FRONT = -(WIN_LAND + GLASS_SLACK)
PCB_BACK_W = GLASS_FRONT - LCD_BOX[3] - PCB_T
PCB_V0 = MOD_V + USB_MOUTH                              # for the USB plug: where the port opens
POST_W = GLASS_FRONT - POST_END                         # where the brackets sit
USB_U = MOD_U
BRACKET_SCREWS = [(MOD_U + sx * BRACKET_X, MOD_V + sy * BRACKET_Y) for sx in (-1, 1) for sy in (-1, 1)]

NFC_UC = CARD_U0 + CARD_W / 2
NFC_VC = CARD_V0 + CARD_H / 2
NFC_U0, NFC_V0 = NFC_UC - NFC_W / 2, NFC_VC - NFC_H / 2
# parts facing the back, long side level: top right and bottom left, seen from the front
NFC_BOSSES = [(NFC_U0 + NFC_W - NFC_HOLE, NFC_V0 + NFC_H - NFC_HOLE), (NFC_U0 + NFC_HOLE, NFC_V0 + NFC_HOLE)]

RAIL_U0 = CARD_U0 - RAIL_PLAY - RAIL_END
RAIL_U1 = CARD_U0 + CARD_W + RAIL_PLAY + RAIL_END
RAIL_W_OUT = RAIL_SLOT + RAIL_LIP_T
RAIL_SCREWS = [(CARD_U0 + 10.0, (RAIL_V0 + RAIL_V1) / 2), (CARD_U0 + CARD_W - 10.0, (RAIL_V0 + RAIL_V1) / 2)]

FRAME = WALL + GAP
BODY_W = PLATE_W + 2 * FRAME
FACE_LEN = PLATE_H + 2 * FRAME
FRONT_T = PLATE_T + LEDGE_T        # thickness of the tilted front wall
Y_TOP = FACE_LEN * CA
Z_TOP = TOE + FACE_LEN * SA
BODY_D = Y_TOP + TOP_FLAT
REBATE = PLATE_T + 0.15

T_ORIGIN = (FRAME, FRAME * CA, TOE + FRAME * SA)

# plate outline: the body's rounded corners, seen on the tilted face, are parts of ellipses.
# The plate follows them one frame width further in.
OUT_A = CORNER_R - FRAME                       # half-width of those ellipses on the plate
OUT_B = CORNER_R / CA - FRAME                  # half-height of the bottom pair
OUT_BT = CORNER_R / SA - FRAME                 # half-height of the top pair
OUT_VT = PLATE_H - OUT_BT                      # centre of the top pair, along the slope
assert TOP_FLAT >= CORNER_R + 1.0

# plate screw blocks: where the level seat lands, front to back
FIX_U = (FIX_IN, PLATE_W - FIX_IN)
_wa = (FIX_SEAT - T_ORIGIN[2] - FIX_V[0] * SA) / CA
_vb = (FIX_SEAT - T_ORIGIN[2] + FIX_DEPTH * CA) / SA
FIX_Y0 = T_ORIGIN[1] + FIX_V[0] * CA - _wa * SA
FIX_Y1 = T_ORIGIN[1] + _vb * CA + FIX_DEPTH * SA
FIX_Y = (FIX_Y0 + FIX_Y1) / 2

# tunnel floor above the desk: the screw pinches the barrel against the tunnel roof with its
# head still 0.5 mm short of the bottom of the recess, so the head ends up inside the base
SOCKET_BASE = CLAMP_LEN + CLAMP_HEAD_DEPTH - 2 * COUPLER_CLEAR - 0.5
SOCKET_Z = SOCKET_BASE + COUPLER_H / 2 + COUPLER_CLEAR             # socket axis above the desk
SOCKET_TOP = SOCKET_Z + COUPLER_H / 2 + COUPLER_CLEAR + SOCKET_ROOF
SOCKET_CLAMP_Y = BODY_D - CLAMP_IN


def socket_x():
    return FRAME + USB_U if SOCKET_X is None else SOCKET_X


# ---------------------------------------------------------------- helpers
def box(u0, u1, v0, v1, w0, w1):
    return cq.Workplane("XY").box(u1 - u0, v1 - v0, w1 - w0, centered=False).translate((u0, v0, w0))


def cyl(u, v, d, w0, w1):
    return cq.Workplane("XY").circle(d / 2).extrude(w1 - w0).translate((u, v, w0))


def lead_in(u, v, w, d=PILOT):
    """the cone at the mouth of a screw hole: the hole starts at w and the screw goes in towards +w"""
    wide = d / 2 + LEAD
    cone = cq.Workplane("XY").circle(wide).workplane(offset=LEAD).circle(d / 2).loft().translate((u, v, w))
    return cone.union(cyl(u, v, 2 * wide, w - 0.3, w + 0.001))


def place(obj):
    """plate frame -> device frame"""
    return obj.rotate((0, 0, 0), (1, 0, 0), TILT).translate(T_ORIGIN)


def unplace(obj):
    """device frame -> plate frame"""
    return obj.translate((-T_ORIGIN[0], -T_ORIGIN[1], -T_ORIGIN[2])).rotate((0, 0, 0), (1, 0, 0), -TILT)


def outline(grow, w0, w1):
    """The plate's outline as a solid between w0 and w1, grown (or shrunk) all round. Plate frame."""
    s = box(-grow, PLATE_W + grow, OUT_B, OUT_VT, w0, w1)
    s = s.union(box(OUT_A, PLATE_W - OUT_A, -grow, PLATE_H + grow, w0, w1))
    for cu in (OUT_A, PLATE_W - OUT_A):
        for cv, b in ((OUT_B, OUT_B), (OUT_VT, OUT_BT)):
            s = s.union(cq.Workplane("XY").ellipse(OUT_A + grow, b + grow).extrude(w1 - w0).translate((cu, cv, w0)))
    return s.intersect(box(-grow, PLATE_W + grow, -grow, PLATE_H + grow, w0, w1))


def plan_prism(inset, z0, z1):
    """The body's footprint, a rounded rectangle, shrunk by `inset`, as a solid. Device frame."""
    return (cq.Workplane("XY").center(BODY_W / 2, BODY_D / 2).rect(BODY_W - 2 * inset, BODY_D - 2 * inset)
            .extrude(z1 - z0).edges("|Z").fillet(CORNER_R - inset).translate((0, 0, z0)))


def half_space(point, normal, size=500):
    """Everything beyond the plane through `point`, on the side `normal` points to."""
    n = cq.Vector(*normal).normalized()
    ref = cq.Vector(1, 0, 0) if abs(n.x) < 0.9 else cq.Vector(0, 1, 0)
    return (cq.Workplane(cq.Plane(origin=tuple(point), xDir=n.cross(ref).normalized(), normal=n))
            .box(size, size, size, centered=(True, True, False)))


def to_device(u, v, w):
    return (T_ORIGIN[0] + u, T_ORIGIN[1] + v * CA - w * SA, T_ORIGIN[2] + v * SA + w * CA)


def print_side_up(obj):
    """plate frame -> print frame, front face on the bed"""
    return obj.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, PLATE_H, 0))


# ---------------------------------------------------------------- face plate
def make_plate():
    p = outline(0, -PLATE_T, 0)
    p = p.faces(">Z").edges().chamfer(0.4)

    # teeth along the top edge. Bevelled at 45 degrees so they print without support
    for uc in tooth_spots():
        tooth = (cq.Workplane("YZ").polyline([(PLATE_H - 0.01, -TONGUE_ROOT), (PLATE_H + TONGUE, -PLATE_T),
                                              (PLATE_H - 0.01, -PLATE_T)]).close()
                 .extrude(TOOTH_W).translate((uc - TOOTH_W / 2, 0, 0)))
        p = p.union(tooth)

    # two blocks low on the back. Their undersides are level, and a screw comes up into each
    inside = outline(-LEDGE - 0.3, -FIX_DEPTH - 1, 0)
    above = cq.Workplane("XY").box(400, 400, 200, centered=False).translate((-100, -100, FIX_SEAT))
    for uc in FIX_U:
        blk = box(uc - FIX_W / 2, uc + FIX_W / 2, FIX_V[0], FIX_V[1], -FIX_DEPTH, -PLATE_T + 0.01).intersect(inside)
        p = p.union(unplace(place(blk).intersect(above)))
    for uc in FIX_U:
        hole = cq.Workplane("XY").circle(PILOT / 2).extrude(FIX_HEAD + FIX_SCREW - FIX_SEAT + 2.0).translate((FRAME + uc, FIX_Y, FIX_SEAT - 1))
        p = p.cut(unplace(hole.union(lead_in(FRAME + uc, FIX_Y, FIX_SEAT))))

    # pocket for the display glass, 1.6 mm behind the front
    g = GLASS_CLEAR
    p = p.cut(cq.Workplane("XY").center(MOD_U, MOD_V).rect(GLASS_W + 2 * g, GLASS_H + 2 * g).extrude(PLATE_T)
              .edges("|Z").fillet(GLASS_R + g).translate((0, 0, -WIN_LAND - PLATE_T)))
    # screen window, chamfered towards the front
    wu0, wu1 = AA_U0 - WIN_MARGIN, AA_U0 + AA_W + WIN_MARGIN
    wv0, wv1 = AA_V0 - WIN_MARGIN, AA_V1 + WIN_MARGIN
    p = p.cut(box(wu0, wu1, wv0, wv1, -PLATE_T - 1, 1))
    c = 1.0
    cham = (cq.Workplane("XY").workplane(offset=0.0).center((wu0 + wu1) / 2, (wv0 + wv1) / 2)
            .rect(wu1 - wu0 + 2 * c, wv1 - wv0 + 2 * c).extrude(-c, taper=45))
    p = p.cut(cham)

    # posts for the display brackets, just above and below the glass
    for (u, v) in BRACKET_SCREWS:
        out_ = 1 if v > MOD_V else -1
        b = cyl(u, v, 6.4, POST_W, -WIN_LAND)
        b = b.union(box(u - 3.2, u + 3.2, min(v, v + out_ * 3.2), max(v, v + out_ * 3.2), POST_W, -PLATE_T + 0.1))
        p = p.union(b)
    for (u, v) in BRACKET_SCREWS:
        p = p.cut(cyl(u, v, PILOT, POST_W - 1, POST_W + 7.0)).cut(lead_in(u, v, POST_W))

    # PN532: two screw posts under its own holes, and a pad with a guide at the other two corners
    g, leg, gt = 0.3, 8.0, 1.6
    guide_h = NFC_PAD + NFC_T + 0.8
    for sx in (0, 1):
        for sy in (1 - sx,):
            cu = NFC_U0 + sx * NFC_W
            cv = NFC_V0 + sy * NFC_H
            du = 1 if sx == 0 else -1
            dv = 1 if sy == 0 else -1
            pu0, pu1 = sorted((cu, cu + du * 7.0))
            pv0, pv1 = sorted((cv, cv + dv * 7.0))
            p = p.union(box(pu0, pu1, pv0, pv1, -PLATE_T - NFC_PAD, -PLATE_T))
            ou, ov = cu - du * g, cv - dv * g            # guide inner corner
            a0, a1 = sorted((ou - du * gt, ou + du * leg))
            b0, b1 = sorted((ov - dv * gt, ov))
            p = p.union(box(a0, a1, b0, b1, -PLATE_T - guide_h, -PLATE_T))
            a0, a1 = sorted((ou - du * gt, ou))
            b0, b1 = sorted((ov - dv * gt, ov + dv * leg))
            p = p.union(box(a0, a1, b0, b1, -PLATE_T - guide_h, -PLATE_T))
    for (u, v) in NFC_BOSSES:
        p = p.union(cyl(u, v, 6.5, -PLATE_T - NFC_PAD, -PLATE_T))
    for (u, v) in NFC_BOSSES:                          # an M3 x 6 through the 1.6 mm board stops short of the end
        p = p.cut(cyl(u, v, PILOT, -PLATE_T - NFC_PAD - 1, -1.0)).cut(lead_in(u, v, -PLATE_T - NFC_PAD))

    # card rail bosses pass through the plate
    for (u, v) in RAIL_SCREWS:
        p = p.union(cyl(u, v, 10.0, -PLATE_T - RAIL_SEAT, -PLATE_T))
        p = p.cut(cyl(u, v, RAIL_BOSS_D + 0.3, -PLATE_T, 1))
        # the pocket closes in a cone, which prints without support, down to a hole for the screw
        cone = (RAIL_BOSS_D + 0.3 - CLEAR) / 2
        p = p.cut(cq.Workplane("XY").circle(CLEAR / 2).workplane(offset=cone).circle((RAIL_BOSS_D + 0.3) / 2).loft()
                  .translate((u, v, -PLATE_T - cone)))
        p = p.cut(cyl(u, v, CLEAR, -PLATE_T - RAIL_SEAT - 1, -PLATE_T))
    return p


# ---------------------------------------------------------------- display bracket, two the same
def make_bracket():
    """Flat bar over two of the module's posts, with two tongues out to the plate's posts.
    Around (0, 0) = the middle of the module; prints flat."""
    b = box(-28.0, 28.0, 32.6, 39.6, 0, BRACKET_T)
    for sx in (-1, 1):
        b = b.union(box(sx * BRACKET_X - 4.2, sx * BRACKET_X + 4.2, 34.0, BRACKET_Y + 3.2, 0, BRACKET_T))
    b = b.edges("|Z").edges(cq.selectors.BoxSelector((-30, 32, -1), (30, 39, 4))).fillet(1.5)
    for sx in (-1, 1):
        b = b.cut(cyl(sx * POST_X, POST_Y, 2.4, -1, BRACKET_T + 1))
        b = b.cut(cyl(sx * BRACKET_X, BRACKET_Y, CLEAR, -1, BRACKET_T + 1))
    return b


def placed_brackets():
    top = make_bracket().translate((MOD_U, MOD_V, POST_W - BRACKET_T))
    return top.union(make_bracket().rotate((0, 0, 0), (0, 0, 1), 180).translate((MOD_U, MOD_V, POST_W - BRACKET_T)))


def screw_heads():
    h = None
    for (u, v) in BRACKET_SCREWS + [(MOD_U + sx * POST_X, MOD_V + sy * POST_Y) for sx in (-1, 1) for sy in (-1, 1)]:
        c = cyl(u, v, 5.6, POST_W - BRACKET_T - 2.4, POST_W - BRACKET_T)
        h = c if h is None else h.union(c)
    return h


# ---------------------------------------------------------------- card rail
def make_rail():
    r = box(RAIL_U0, RAIL_U1, RAIL_V0, RAIL_V1, 0, RAIL_W_OUT)                         # floor
    r = r.union(box(RAIL_U0, RAIL_U1, RAIL_V1, RAIL_V1 + RAIL_LIP, RAIL_SLOT, RAIL_W_OUT))   # lip
    r = r.union(box(RAIL_U0, RAIL_U0 + RAIL_END, RAIL_V1, RAIL_V1 + RAIL_LIP, 0, RAIL_W_OUT))
    r = r.union(box(RAIL_U1 - RAIL_END, RAIL_U1, RAIL_V1, RAIL_V1 + RAIL_LIP, 0, RAIL_W_OUT))
    low = cq.selectors.BoxSelector((RAIL_U0 - 1, RAIL_V0 - 1, -1), (RAIL_U1 + 1, RAIL_V0 + 1, RAIL_W_OUT + 1))
    r = r.edges("|Z").edges(low).fillet(2.5)          # the two lower outside corners
    r = r.faces(">Z").edges().chamfer(0.4)
    for (u, v) in RAIL_SCREWS:
        r = r.union(cyl(u, v, RAIL_BOSS_D, -PLATE_T, 0))
    for (u, v) in RAIL_SCREWS:
        r = r.cut(cyl(u, v, PILOT, -PLATE_T - 1, RAIL_W_OUT - 0.7)).cut(lead_in(u, v, -PLATE_T))
    return r


# ---------------------------------------------------------------- body
def profile(points, x0, x1):
    return (cq.Workplane("YZ").polyline(points).close().extrude(x1 - x0).translate((x0, 0, 0)))


def half_space_behind(w_limit):
    """everything behind the plane w = w_limit (device frame)"""
    big = box(-50, PLATE_W + 50, -80, PLATE_H + 80, w_limit - 150, w_limit)
    return place(big)


def make_envelope():
    """The outside shape, solid."""
    R = CORNER_R
    outer_pts = [(0, 0), (0, TOE), (Y_TOP, Z_TOP), (BODY_D, Z_TOP), (BODY_D, 0)]
    outer = profile(outer_pts, 0, BODY_W)
    # the top rolls over into the back
    top_back = cq.selectors.BoxSelector((-1, BODY_D - 1, Z_TOP - 1), (BODY_W + 1, BODY_D + 1, Z_TOP + 1))
    outer = outer.edges("|X").edges(top_back).fillet(R)
    # seen from above: four rounded corners
    outer = outer.intersect(plan_prism(0, -1, Z_TOP + 5))
    # seen from the front: the two top corners rounded the same
    front = (cq.Workplane("XZ").center(BODY_W / 2, (Z_TOP - 30) / 2).rect(BODY_W, Z_TOP + 30)
             .extrude(-(BODY_D + 20)).translate((0, -10, 0)))
    top_sides = cq.selectors.BoxSelector((-1, -20, Z_TOP - 1), (BODY_W + 1, BODY_D + 20, Z_TOP + 1))
    outer = outer.intersect(front.edges("|Y").edges(top_sides).fillet(R))
    # where the three curves meet at the two top back corners, a piece of a ball makes them one surface
    yc, zc = BODY_D - R, Z_TOP - R
    # (the ball's own poles are turned away from the corner, so they leave no flaw in the mesh)
    for xc, x0, x1, axis in ((R, -1, R, (1, 1, 0)), (BODY_W - R, BODY_W - R, BODY_W + 1, (1, -1, 0))):
        corner = box(x0, x1, yc, BODY_D + 1, zc, Z_TOP + 1)
        ball = cq.Workplane("XY").sphere(R, direct=axis).translate((xc, yc, zc))
        outer = outer.cut(corner.cut(ball))
    # ease the edge that runs round the face, and the base
    face = cq.selectors.ParallelDirSelector(cq.Vector(0, -SA, CA))
    outer = outer.faces(face).edges().fillet(EDGE_R)
    outer = outer.faces("<Z").edges().chamfer(BASE_CHAMFER)
    return outer


def make_cavity():
    """The hollow inside. Its top is cut back with flat slopes that follow the rounded outside,
    so the walls keep their thickness and nothing inside needs support."""
    R = CORNER_R
    # inner cavity: every wall offset inwards
    nin = (SA, -CA)                                   # inward normal of the tilted wall
    q = (0 + FRONT_T * nin[0], TOE + FRONT_T * nin[1])  # a point on the inner tilted line
    def on_line_y(y):                                 # z on the inner tilted line at depth y
        return q[1] + (y - q[0]) / CA * SA
    def on_line_z(z):
        return q[0] + (z - q[1]) / SA * CA
    y_front = WALL
    z_ceiling = Z_TOP - WALL
    y_back = BODY_D - WALL
    inner_pts = [(y_front, FLOOR), (y_front, on_line_y(y_front))]
    if on_line_z(z_ceiling) < y_back:
        inner_pts += [(on_line_z(z_ceiling), z_ceiling), (y_back, z_ceiling)]
    else:
        inner_pts += [(y_back, on_line_y(y_back))]
    inner_pts += [(y_back, FLOOR)]
    inner = profile(inner_pts, WALL, BODY_W - WALL).intersect(plan_prism(WALL, -1, Z_TOP + 5))
    rin = R - WALL - 1.0
    yc, zc = BODY_D - R, Z_TOP - R
    slopes = (((BODY_W / 2, yc, zc), (0, 1, 1)),                                   # under the roll into the back
              ((R, BODY_D / 2, zc), (-1, 0, 1)), ((BODY_W - R, BODY_D / 2, zc), (1, 0, 1)),   # under the top corners
              ((R, yc, zc), (-1, 1, 1)), ((BODY_W - R, yc, zc), (1, 1, 1)))        # under the two top back corners
    for pt, n in slopes:
        k = rin / math.sqrt(sum(c * c for c in n))
        inner = inner.cut(half_space([pt[i] + n[i] * k for i in range(3)], n))
    return inner.intersect(under_roof())


def under_roof():
    """Everything that may stay hollow under the roof that holds up the frame above the opening.

    The roof starts on the back wall and rises at ROOF_SLOPE to the top edge of the opening,
    following that edge round its two top corners. It is the opening's top edge swept back and
    down, so no part of it leans more than ROOF_SLOPE, and the frame is printed on top of it."""
    w0 = -(FRONT_T + 0.2)                                  # the back of the opening
    top = outline(-LEDGE, w0, w0 + 0.1).intersect(box(-80, PLATE_W + 80, OUT_VT - 1.0, PLATE_H + 5, w0 - 1, w0 + 1))
    shape = box(-80, PLATE_W + 80, -300, OUT_VT, w0, w0 + 0.1).union(top)      # the opening's top, and everything below it
    wdir = cq.Vector(0, -SA, CA)
    face = place(shape).faces(cq.selectors.DirectionMinMaxSelector(wdir, False)).val()
    a = math.radians(ROOF_SLOPE)
    swept = cq.Solid.extrudeLinear(face, cq.Vector(0, math.cos(a), -math.sin(a)) * 260)
    return cq.Workplane("XY").add(swept)


def tooth_spots():
    return [PLATE_W / 2 + (i - (TOOTH_N - 1) / 2) * TOOTH_PITCH for i in range(TOOTH_N)]


def foot_spots():
    return [(FOOT_FRONT_IN, FOOT_FRONT), (BODY_W - FOOT_FRONT_IN, FOOT_FRONT),
            (FOOT_IN, BODY_D - FOOT_IN), (BODY_W - FOOT_IN, BODY_D - FOOT_IN)]


def make_body(feet=True):
    outer, inner = make_envelope(), make_cavity()
    body = outer.cut(inner)

    # rebate for the plate, then the opening behind it
    body = body.cut(place(outline(GAP, -REBATE, 20)))
    body = body.cut(place(outline(-LEDGE, -FRONT_T - 0.2, 1)))

    # pockets under the top of the frame, one for each of the plate's teeth
    for uc in tooth_spots():
        body = body.cut(place(box(uc - TOOTH_W / 2 - 0.4, uc + TOOTH_W / 2 + 0.4, PLATE_H, PLATE_H + TONGUE + 0.4, -REBATE, -LIP_T)))

    # posts for the two plate screws: head recessed in the base, clearance hole up to the seat
    for uc in FIX_U:
        x = FRAME + uc
        body = body.union(cq.Workplane("XY").box(FIX_W + 1.0, FIX_Y1 - FIX_Y0 + 1.0, FIX_SEAT - 0.2 - (FLOOR - 0.2), centered=False)
                          .translate((x - FIX_W / 2 - 0.5, FIX_Y0 - 0.5, FLOOR - 0.2)))
    for uc in FIX_U:
        x = FRAME + uc
        body = body.cut(cyl(x, FIX_Y, CLEAR, -1, FIX_SEAT))
        body = body.cut(cyl(x, FIX_Y, CSK_D, -1, FIX_HEAD))
        body = body.cut(cq.Workplane("XY").center(x, FIX_Y).circle(CSK_D / 2).extrude((CSK_D - CLEAR) / 2, taper=45).translate((0, 0, FIX_HEAD)))

    # USB-C socket: a block on the floor against the back wall, with a tunnel for the barrel
    # and a clamp screw up through the base, so it can be set or loosened with the case closed
    sx = socket_x()
    tw, th = COUPLER_W + 2 * COUPLER_CLEAR, COUPLER_H + 2 * COUPLER_CLEAR
    body = body.union(box(sx - tw / 2 - SOCKET_SIDE, sx + tw / 2 + SOCKET_SIDE,
                          BODY_D - SOCKET_LEN, BODY_D - WALL + 0.1, FLOOR - 0.2, SOCKET_TOP))
    tunnel = (cq.Workplane("XZ").center(sx, SOCKET_Z).slot2D(tw, th, 0)
              .extrude(-(SOCKET_LEN + 2)).translate((0, BODY_D - SOCKET_LEN - 1, 0)))
    body = body.cut(tunnel)
    body = body.cut(cyl(sx, SOCKET_CLAMP_Y, PILOT, -1, SOCKET_Z))
    body = body.cut(cyl(sx, SOCKET_CLAMP_Y, CLAMP_HEAD_D, -1, CLAMP_HEAD_DEPTH))
    body = body.cut(lead_in(sx, SOCKET_CLAMP_Y, CLAMP_HEAD_DEPTH))

    # feet: a hole right through the base for each stem, on a pad that makes the base 3 mm there.
    # The front pair sits at the front edge, under the sloping front wall, which is high enough there
    # to clear the stems.
    if feet:
        for fx, fy in foot_spots():
            body = body.union(cyl(fx, fy, FOOT_HOLE + 7.0, FLOOR - 0.2, FOOT_BASE))
        for fx, fy in foot_spots():
            body = body.cut(cyl(fx, fy, FOOT_HOLE, -1, FOOT_BASE + 1))
            body = body.cut(cq.Workplane("XY").center(fx, fy).circle(FOOT_HOLE / 2 + 0.4).extrude(0.4, taper=45))   # eases the first layers
    return body


# ---------------------------------------------------------------- reference solids (not printed)
def ref_board():
    f = GLASS_FRONT
    m = lambda x0, x1, y0, y1, d0, d1: box(MOD_U + x0, MOD_U + x1, MOD_V + y0, MOD_V + y1, f - d1, f - d0)
    glass = (cq.Workplane("XY").center(MOD_U, MOD_V).rect(GLASS_W, GLASS_H).extrude(GLASS_T).edges("|Z").fillet(GLASS_R)
             .translate((0, 0, f - GLASS_T)))
    w, y0, y1, d = LCD_BOX
    pcb = m(-w / 2, w / 2, y0, y1, GLASS_T, d).union(m(-PCB_W / 2, PCB_W / 2, -PCB_H / 2, PCB_H / 2, d, d + PCB_T))
    back = d + PCB_T
    parts = m(-26.5, 26.5, -30.5, 38.5, back, 11.0)                       # chips and sockets
    parts = parts.union(m(-27, 27, -38.5, -30.4, back, 10.8)).union(m(*HEADER[:4], back, HEADER[4]))
    parts = parts.union(m(-4.5, 4.5, USB_MOUTH, -32.4, back, 10.8))       # USB-C socket
    for sx in (-1, 1):
        for sy in (-1, 1):
            parts = parts.union(cyl(MOD_U + sx * POST_X, MOD_V + sy * POST_Y, 4.0, POST_W, f - back))
    return pcb, glass, parts


def ref_plug(size=PLUG_HEAD, back=0.0):
    """The 90-degree plug head: out of the port along the board, then standing off its back.
    Plate frame. `back` widens it past the port mouth, as Open Clock's pocket does."""
    w, reach, rise = size
    return box(USB_U - w / 2, USB_U + w / 2, PCB_V0 - reach, PCB_V0 + back, PCB_BACK_W - rise, PCB_BACK_W + 1.5)


def ref_socket():
    """The socket barrel, its face flush with the back of the body. Device frame."""
    return (cq.Workplane("XZ").center(socket_x(), SOCKET_Z).slot2D(COUPLER_W, COUPLER_H, 0)
            .extrude(-SOCKET_LEN).translate((0, BODY_D - SOCKET_LEN, 0)))


def ribbon_ends():
    """Where the ribbon leaves the plug head and where it meets the socket: (y, z) points and
    unit directions in the device frame. It leaves the head square to the board and arrives level."""
    w, reach, rise = PLUG_HEAD
    a = to_device(USB_U, PCB_V0 - reach / 2, PCB_BACK_W - rise)
    return (a[1], a[2]), (SA, -CA), (BODY_D - SOCKET_LEN, SOCKET_Z), (1.0, 0.0)


def _walk(start, heading, steps, step=1.0):
    """Trace lines and arcs from a point: steps are ("line", length) or ("arc", turn in degrees
    with + anticlockwise, radius). Returns the points, in the device frame's (y, z)."""
    (y, z), h, pts = start, heading, [start]
    for kind, amount, *rest in steps:
        if kind == "line":
            n = max(1, int(amount / step))
            for i in range(n):
                y += math.cos(h) * amount / n
                z += math.sin(h) * amount / n
                pts.append((y, z))
        else:
            r, turn = rest[0], math.radians(amount)
            n = max(4, int(abs(turn) * r / step))
            sgn = 1 if turn > 0 else -1
            cy, cz = y - sgn * math.sin(h) * r, z + sgn * math.cos(h) * r
            for i in range(1, n + 1):
                hh = h + turn * i / n
                pts.append((cy + sgn * math.sin(hh) * r, cz - sgn * math.cos(hh) * r))
            y, z = pts[-1]
            h += turn
    return pts


def ribbon_path(length=None, lean=0.0, top_r=None):
    """Centre line of the ribbon between the plug head and the socket.
    length None: the shortest run, straight - one bend - straight.
    Otherwise the way a ribbon of that free length lies: it turns up behind the plug head, arches
    over and comes down into the socket. `lean` tips the arch back (degrees from upright) and
    `top_r` is the radius over the top; the two lower bends are RIBBON_R.
    Returns None when that shape does not close with this length."""
    p0, d0, p3, d1 = ribbon_ends()
    h0 = math.atan2(d0[1], d0[0])
    if length is None:
        t = (p3[1] - p0[1]) / d0[1]                  # along the head's direction to the socket's height
        run = p3[0] - (p0[0] + d0[0] * t)            # from there level to the socket
        assert t > 0 and run > 0, "the plug head and the socket no longer face each other"
        tangent = min(t, run) * 0.98
        r = tangent / math.tan(-h0 / 2)
        return _walk(p0, h0, [("line", t - tangent), ("arc", math.degrees(-h0), r), ("line", run - tangent)], 0.25)
    r, rt = RIBBON_R, top_r or RIBBON_R
    u = math.radians(90 - lean)                      # direction of the leg going up
    turn1, turn3 = math.degrees(u - h0), 180 - math.degrees(u)
    # everything but the two legs and the last straight, walked once to see where it ends up
    fixed = _walk((0.0, 0.0), h0, [("arc", turn1, r), ("arc", -180, rt), ("arc", turn3, r)])[-1]
    diff = ((p3[1] - p0[1]) - fixed[1]) / math.sin(u)            # leg up minus leg down
    run = (p3[0] - p0[0]) - fixed[0] - math.cos(u) * diff
    arcs = math.radians(turn1 + turn3) * r + math.pi * rt
    total = length - arcs - run                                   # leg up plus leg down
    up_leg, down_leg = (total + diff) / 2, (total - diff) / 2
    if run < 0 or up_leg < 0 or down_leg < 0:
        return None
    return _walk(p0, h0, [("arc", turn1, r), ("line", up_leg), ("arc", -180, rt), ("line", down_leg),
                          ("arc", turn3, r), ("line", run)])


def ribbon_fit(length):
    """The arch that keeps a ribbon of this length furthest from everything, judged on the section
    through the socket: (clearance, lean, top radius, points), or None if no arch closes."""
    p0, d0, p3, d1 = ribbon_ends()
    rise = PLUG_HEAD[2]
    best = None
    for lean in range(0, 45, 5):
        for rt in (RIBBON_R, 7.5, 10.0, 12.5, 15.0, 20.0):
            pts = ribbon_path(length, lean, rt)
            if pts is None:
                continue
            room = 1e9
            for y, z in pts[3:-3]:
                board = (y - p0[0]) * d0[0] + (z - p0[1]) * d0[1] + rise - 6.0     # 6 mm for the parts on its back
                wall = BODY_D - WALL - y
                block = max(BODY_D - SOCKET_LEN - y, z - SOCKET_TOP)
                room = min(room, board, wall, z - FLOOR, block)
            if best is None or room > best[0]:
                best = (room, lean, rt, pts)
    return best


def ribbon_stats(pts):
    """(length, tightest bend radius) of a path"""
    length, rmin = 0.0, 1e9
    for i in range(1, len(pts)):
        length += math.hypot(pts[i][0] - pts[i - 1][0], pts[i][1] - pts[i - 1][1])
    for i in range(1, len(pts) - 1):
        (x1, y1), (x2, y2), (x3, y3) = pts[i - 1], pts[i], pts[i + 1]
        a_, b_, c_ = math.hypot(x2 - x1, y2 - y1), math.hypot(x3 - x2, y3 - y2), math.hypot(x3 - x1, y3 - y1)
        area = abs((x2 - x1) * (y3 - y1) - (x3 - x1) * (y2 - y1)) / 2
        if area > 1e-9:
            rmin = min(rmin, a_ * b_ * c_ / (4 * area))
    return length, rmin


def ref_ribbon(pts):
    """As wide as everything the ribbon sweeps on its way sideways from the plug to the socket."""
    left, right = [], []
    for i, (y, z) in enumerate(pts):
        j0, j1 = max(i - 1, 0), min(i + 1, len(pts) - 1)
        ty, tz = pts[j1][0] - pts[j0][0], pts[j1][1] - pts[j0][1]
        L = math.hypot(ty, tz)
        ny, nz = -tz / L * RIBBON_T / 2, ty / L * RIBBON_T / 2
        left.append((y + ny, z + nz))
        right.append((y - ny, z - nz))
    return (cq.Workplane("YZ").polyline(left + right[::-1]).close().extrude(RIBBON_W + abs(FRAME + USB_U - socket_x()))
            .translate((min(socket_x(), FRAME + USB_U) - RIBBON_W / 2, 0, 0)))


def gap(a, b):
    """smallest distance between two solids"""
    from OCP.BRepExtrema import BRepExtrema_DistShapeShape
    d = BRepExtrema_DistShapeShape(a.val().wrapped, b.val().wrapped)
    d.Perform()
    return d.Value()


def ref_feet():
    """The four feet pushed home: stems inside the case, heads under it. Device frame."""
    stems = heads = None
    for fx, fy in foot_spots():
        st, hd = cyl(fx, fy, FOOT_HOLE + 0.4, FOOT_BASE, FOOT_STEM), cyl(fx, fy, FOOT_HEAD_D, -FOOT_HEAD_H, 0)
        stems = st if stems is None else stems.union(st)
        heads = hd if heads is None else heads.union(hd)
    return stems, heads


def ref_nfc():
    return box(NFC_U0, NFC_U0 + NFC_W, NFC_V0, NFC_V0 + NFC_H, -PLATE_T - NFC_PAD - NFC_T, -PLATE_T - NFC_PAD)


def ref_card():
    return box(CARD_U0, CARD_U0 + CARD_W, CARD_V0, CARD_V1, 0.02, 0.02 + CARD_T)


def plate_going_in(plate, angle, back):
    """The plate part-way through fitting: its bottom lifted by `angle` degrees about the frame's
    top lip, and drawn `back` mm down its own plane. Device frame."""
    pv, pw = PLATE_H + GAP, -LIP_T
    a = math.radians(angle)
    return place(plate.rotate((0, pv, pw), (1, pv, pw), -angle).translate((0, -back * math.cos(a), back * math.sin(a))))


# how the plate goes in: held about 10 degrees open, slid up until the tongue is under the lip,
# then hinged shut. (degrees lifted, mm still to slide)
FIT_STEPS = ((10, 5.0), (10, 2.0), (10, 0.5), (8, 0.5), (6, 0.0), (4, 0.0), (2, 0.0), (1, 0.0))


def vol(a, b):
    try:
        return a.intersect(b).val().Volume()
    except Exception:
        return 0.0


# ---------------------------------------------------------------- main
def main():
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
    os.makedirs(out, exist_ok=True)

    plate, rail, body = make_plate(), make_rail(), make_body()
    pcb, glass, parts = ref_board()
    nfc, card = ref_nfc(), ref_card()
    stems, heads = ref_feet()

    print("plate      %.1f x %.1f x %.1f" % (PLATE_W, PLATE_H, PLATE_T))
    print("body       %.1f wide x %.1f deep x %.1f tall, face at %.0f deg" % (BODY_W, BODY_D, Z_TOP, TILT))
    print("screen window u %.2f..%.2f  v %.2f..%.2f" % (AA_U0 - WIN_MARGIN, AA_U0 + AA_W + WIN_MARGIN, AA_V0 - WIN_MARGIN, AA_V1 + WIN_MARGIN))
    print("module middle u %.1f v %.1f, posts end %.1f behind the front" % (MOD_U, MOD_V, -POST_W))
    brackets, screws = placed_brackets(), screw_heads()
    print("card zone  u %.1f..%.1f  v %.1f..%.1f" % (CARD_U0, CARD_U0 + CARD_W, CARD_V0, CARD_V1))
    print("PN532 centre u %.1f v %.1f" % (NFC_UC, NFC_VC))

    checks = {
        "plate vs body": vol(place(plate), body),
        "plate vs display glass": vol(plate, glass),
        "plate vs display PCB": vol(plate, pcb),
        "plate vs PN532": vol(plate, nfc),
        "plate vs parts behind the display": vol(plate, parts),
        "brackets vs plate": vol(brackets, plate),
        "brackets vs display module": vol(brackets, pcb.union(parts).union(glass)),
        "brackets and screws vs body": vol(body, place(brackets.union(screws))),
        "brackets and screws vs USB plug": vol(brackets.union(screws), ref_plug()),
        "brackets and screws vs reader": vol(brackets.union(screws), nfc),
        "plate vs card ledge": vol(plate, rail),
        "rail vs card": vol(rail, card),
        "body vs display board + parts": vol(body, place(pcb.union(parts))),
        "body vs PN532": vol(body, place(nfc)),
        "body vs USB plug head": vol(body, place(ref_plug())),
        "body vs USB socket barrel": vol(body, ref_socket()),
        "body vs rail": vol(body, place(rail)),
        "foot stems vs plate, board and reader": vol(stems, place(plate.union(pcb).union(parts).union(nfc))),
        "foot stems vs USB plug and socket": vol(stems, place(ref_plug()).union(ref_socket())),
    }
    checks["display board behind it (%d positions)" % len(FIT_STEPS)] = max(vol(plate_going_in(pcb.union(glass).union(parts).union(brackets).union(screws), ang, back), body) for ang, back in FIT_STEPS)
    checks["plate on its way in (%d positions)" % len(FIT_STEPS)] = max(vol(plate_going_in(plate, ang, back), body) for ang, back in FIT_STEPS)
    bad = 0
    for k, v in checks.items():
        limit = 0.05 if k.startswith("plate on its way") else 0.5
        flag = "ok" if v < limit else "CLASH"
        bad += v >= limit
        print("  %-40s %8.2f mm3  %s" % (k, v, flag))

    tip = FIX_HEAD + FIX_SCREW
    print("Feet: 4 x %.1f mm holes through a %.1f mm base at" % (FOOT_HOLE, FOOT_BASE), [(round(x, 1), round(y, 1)) for x, y in foot_spots()],
          "- the case stands %.0f mm off the desk" % FOOT_HEAD_H)
    print("Hidden plate fixing")
    print("  %d teeth, %.0f mm wide, reach %.1f mm under a %.1f mm lip along the top" % (TOOTH_N, TOOTH_W, TONGUE, LIP_T))
    print("  2 x M3 x %.0f countersunk from below at x = %.1f and %.1f, y = %.1f; head %.1f mm inside the base, %.1f mm of thread in the plate"
          % (FIX_SCREW, FRAME + FIX_U[0], FRAME + FIX_U[1], FIX_Y, FIX_HEAD, tip - FIX_SEAT))

    head = place(ref_plug())
    print("USB-C ribbon extension (Open Clock sizes)")
    print("  socket axis %.1f mm above the desk, %.1f mm from the left side (seen from the front)" % (SOCKET_Z, socket_x()))
    print("  clamp screw M3 x %.0f from below, %.0f mm in from the back face, %.1f mm of thread in the plastic"
          % (CLAMP_LEN, CLAMP_IN, SOCKET_BASE - CLAMP_HEAD_DEPTH))
    print("  plug head to the nearest part of the body %.1f mm" % gap(body, head))
    print("  plug head to the socket block %.1f mm" % (BODY_D - SOCKET_LEN - max(v.Y for v in head.vertices().vals())))
    p0, d0, p3, d1 = ribbon_ends()
    print("  ribbon leaves the plug head %.1f mm above the desk, %.1f mm in front of the socket block, aimed %.0f deg below level"
          % (p0[1], p3[0] - p0[0], math.degrees(math.acos(d0[0]))))
    print("  the ribbon also has to run %.1f mm sideways" % abs(FRAME + USB_U - socket_x()))
    board_solid = place(pcb.union(parts))
    shown = None
    for L in RIBBON_LENGTHS:
        fit = ribbon_fit(L)
        if fit is None:
            print("  %3.0f mm ribbon: too short to arch at %.0f mm radius" % (L, RIBBON_R))
            continue
        _, lean, rt, pts = fit
        rb = ref_ribbon(pts)
        shown = shown or rb
        hit = vol(body, rb) + vol(board_solid, rb) + vol(stems, rb)
        flag = "ok" if hit < 0.5 else "CLASH"
        bad += hit >= 0.5
        print("  %3.0f mm ribbon: arch %.0f mm across, leaning back %d deg, top %.0f mm above the desk, %.1f mm from the board, %.1f mm from the body  %s"
              % (L, 2 * rt, lean, max(z for _, z in pts), gap(board_solid, rb), gap(body, rb), flag))

    exp = cq.exporters.export
    kw = dict(tolerance=0.02, angularTolerance=0.1)
    sx = socket_x()
    exp(print_side_up(plate), os.path.join(out, "face_plate.stl"), **kw)
    half = COUPLER_W / 2 + COUPLER_CLEAR + SOCKET_SIDE + 3
    sample = make_body(feet=False).intersect(box(sx - half, sx + half, BODY_D - SOCKET_LEN - 3, BODY_D + 1, -1, SOCKET_TOP + 3))
    exp(sample.translate((-(sx - half), -(BODY_D - SOCKET_LEN - 3), 0)), os.path.join(out, "usb_socket_test.stl"), **kw)
    exp(body, os.path.join(out, "body.stl"), **kw)
    exp(body, os.path.join(out, "body.step"))
    rail_print = rail.rotate((0, 0, 0), (1, 0, 0), 180).translate((-RAIL_U0, RAIL_V1 + RAIL_LIP, RAIL_W_OUT))
    exp(rail_print, os.path.join(out, "card_rail.stl"), **kw)
    exp(rail_print, os.path.join(out, "card_rail.step"))
    flat = make_bracket().translate((28.0, -32.6, 0))
    exp(flat, os.path.join(out, "bracket.stl"), **kw)
    exp(flat, os.path.join(out, "bracket.step"))
    exp(print_side_up(plate), os.path.join(out, "face_plate.step"))

    # a print mesh with a gap in it slices badly, so that counts as a failure too
    try:
        import trimesh
        for name in ("body", "face_plate", "bracket", "card_rail", "usb_socket_test"):
            m = trimesh.load(os.path.join(out, name + ".stl"))
            closed = m.is_watertight and len(m.split(only_watertight=False)) == 1
            bad += not closed
            print("  mesh %-34s %s" % (name + ".stl", "ok" if closed else "OPEN"))
    except ImportError:
        print("  (trimesh not installed: print meshes not checked for gaps)")

    # will each part print without supports, standing the way its STL stands?
    try:
        import trimesh, printcheck
        print("Printing without supports (walls may lean %.0f degrees, bridges up to %.0f mm)" % (printcheck.MAX_OVERHANG, 2 * printcheck.MAX_REACH))
        for name, h in (("body", 0.16), ("face_plate", 0.2), ("bracket", 0.2), ("card_rail", 0.2), ("usb_socket_test", 0.16)):
            bad += printcheck.report(name + ".stl", printcheck.check(trimesh.load(os.path.join(out, name + ".stl")), h))
    except ImportError:
        print("  (trimesh or shapely not installed: parts not checked for unsupported layers)")

    asm = cq.Assembly()
    asm.add(body, name="body", color=cq.Color(0.08, 0.08, 0.08))
    asm.add(place(plate), name="face_plate", color=cq.Color(0.06, 0.06, 0.06))
    asm.add(place(rail), name="card_rail", color=cq.Color(0.06, 0.06, 0.06))
    asm.add(place(pcb.union(glass)), name="display_board_ref", color=cq.Color(0.1, 0.2, 0.4))
    asm.add(place(brackets), name="display_brackets", color=cq.Color(0.06, 0.06, 0.06))
    asm.add(place(nfc), name="pn532_ref", color=cq.Color(0.6, 0.1, 0.1))
    asm.add(place(card), name="card_ref", color=cq.Color(0.9, 0.9, 0.88))
    asm.save(os.path.join(out, "tapdeck_assembly.step"))

    # placed meshes for the renders
    placed = os.path.join(out, "placed")
    os.makedirs(placed, exist_ok=True)
    exp(body, os.path.join(placed, "body.stl"), **kw)
    exp(place(plate), os.path.join(placed, "face_plate.stl"), **kw)
    exp(place(rail), os.path.join(placed, "card_rail.stl"), **kw)
    exp(heads, os.path.join(placed, "feet.stl"), **kw)
    exp(plate_going_in(plate, 10, 2.0), os.path.join(placed, "face_plate_open.stl"), **kw)
    exp(place(glass), os.path.join(placed, "glass.stl"), **kw)
    exp(place(pcb.union(parts)), os.path.join(placed, "board.stl"), **kw)
    exp(place(brackets), os.path.join(placed, "brackets.stl"), **kw)
    exp(place(nfc), os.path.join(placed, "pn532.stl"), **kw)
    exp(place(card), os.path.join(placed, "card.stl"), **kw)
    exp(head, os.path.join(placed, "plug.stl"), **kw)
    exp(ref_socket(), os.path.join(placed, "socket.stl"), **kw)
    exp(shown, os.path.join(placed, "ribbon.stl"), **kw)
    # cut-away at the socket, for the section view
    keep = box(sx, BODY_W + 5, -5, BODY_D + 5, -5, Z_TOP + 5)
    exp(body.intersect(keep), os.path.join(placed, "body_cut.stl"), **kw)
    exp(place(plate).intersect(keep), os.path.join(placed, "face_plate_cut.stl"), **kw)
    print("exported to", out)
    return bad


if __name__ == "__main__":
    sys.exit(1 if main() else 0)
