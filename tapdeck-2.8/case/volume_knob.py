"""The body with a volume knob on its right side, and the knob. For all three versions.

The body is case.py's own, with a hole for the shaft and four posts for the encoder board. Everything
else (face plate, card ledge, display brackets) stays as it is.

The board is Adafruit's I2C rotary encoder breakout, product 5880 (encoder fitted) or 4991 (without).
Its size and holes are from Adafruit's board file, github.com/adafruit/Adafruit-I2C-QT-Rotary-Encoder-PCB.
It is held by its own four holes, so the encoder's threaded neck and nut are not needed.
For Arduino's Modulino Knob see volume_knob_modulino.py.

Run:  python3 volume_knob.py     -> out/body_volume_knob.*, out/volume_knob_15.*, out/volume_knob_20.*
"""
import importlib.util
import os
import sys

import cadquery as cq

HERE = os.path.dirname(os.path.abspath(__file__))


def load(version):
    path = os.path.join(HERE, "..", "..", "tapdeck-" + version, "case", "case.py")
    spec = importlib.util.spec_from_file_location("case_" + version.replace(".", "_").replace("-", "_"), path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


case = load("2.8")

# ---------------------------------------------------------------- parameters (mm)
KNOB_Y, KNOB_Z = 58.0, 43.0     # middle of the shaft: from the front edge, above the base
SHAFT_HOLE = 10.5               # the threaded neck (9 mm) passes with room to spare

PCB, PCB_T = 25.4, 1.6
HOLES = 20.32 / 2               # its four 2.5 mm holes, from the middle
ENC_BODY = 14.0                 # the encoder's square body, which sits on the board turned by 45 degrees
ENC_H = 7.0                     # how high it stands on the board, at most
STANDOFF = 10.6                 # board to wall. The encoder needs 7.6; the rest makes the knob less tall
CONNECTOR_H = 3.2               # the cable sockets on the board's other side
PLUG = 9.0                      # a plug and the bend of its cable, past the edge of the board

POST_W = 6.0
SCREW_PILOT, SCREW_DEPTH = 1.6, 5.6   # M2 x 6 through the board: 4.4 mm of thread

KNOB_D = 36.0
KNOB_GAP = 1.2                  # knob to wall. Pressing it moves it by 0.5
SHAFT_D, SHAFT_FLAT = 6.15, 4.65      # 6 mm shaft with a flat, 4.5 mm across. Tight or loose? Change it here
NECK_ROOM = (11.0, 1.0)         # hollow under the knob. The threaded neck ends inside the wall
KNOB_TOP = 1.8                  # plastic over the end of the shaft
RIBS = 60

WALL_IN = case.BODY_W - case.WALL


def bx(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def across(y, z, d, x0, x1):
    """a cylinder lying along X"""
    return cq.Workplane("YZ").center(y, z).circle(d / 2).extrude(x1 - x0).translate((x0, 0, 0))


def encoder_space(size, x0, x1):
    return (cq.Workplane("YZ").transformed(rotate=(0, 0, 45)).rect(size, size).extrude(x1 - x0)
            .translate((x0, KNOB_Y, KNOB_Z)))


def posts():
    """Four posts out of the wall. Each stands on a slope of 45 degrees, so it prints without support."""
    tip = WALL_IN - STANDOFF
    all_ = None
    for sy in (-1, 1):
        for sz in (-1, 1):
            y, z = KNOB_Y + sy * HOLES, KNOB_Z + sz * HOLES
            h = POST_W / 2
            p = (cq.Workplane("XZ").polyline([(tip, z - h), (tip, z + h), (WALL_IN + 0.5, z + h),
                                              (WALL_IN + 0.5, z - h - STANDOFF - 0.5)]).close()
                 .extrude(-POST_W).translate((0, y - h, 0)))
            all_ = p if all_ is None else all_.union(p)
    all_ = all_.cut(encoder_space(ENC_BODY + 1.4, tip - 1, WALL_IN))
    for sy in (-1, 1):
        for sz in (-1, 1):
            all_ = all_.cut(across(KNOB_Y + sy * HOLES, KNOB_Z + sz * HOLES, SCREW_PILOT, tip - 1, tip + SCREW_DEPTH))
    return all_


def body_with(the_posts, hole):
    b = case.make_body().union(the_posts)
    b = b.cut(across(KNOB_Y, KNOB_Z, hole, WALL_IN - 0.01, case.BODY_W + 1))
    ease = (cq.Workplane("YZ").center(KNOB_Y, KNOB_Z).circle(hole / 2).workplane(offset=0.6)
            .circle(hole / 2 + 0.6).loft().translate((case.BODY_W - 0.6, 0, 0)))
    return b.cut(ease)


def make_body():
    return body_with(posts(), SHAFT_HOLE)


def make_knob(shaft):
    """`shaft`: how far the shaft stands out of the encoder's body."""
    return knob_shape(shaft - (STANDOFF - ENC_H) - case.WALL - KNOB_GAP, NECK_ROOM[1])


def knob_shape(reach, neck, flat=60.0, skirt=0.0):
    """`reach`: how much of the shaft is inside the knob. `neck`: how deep the hollow for the encoder's neck is.
    `flat`: how long the flat at the end of the shaft is. `skirt`: how much further than the inside the rim goes
    towards the wall. Prints top down; z = 0 is the side of the inside that faces the wall."""
    h = reach + KNOB_TOP
    k = cq.Workplane("XY").circle(KNOB_D / 2).extrude(h)
    k = k.faces(">Z").edges().chamfer(1.2).faces("<Z").edges().chamfer(0.5)
    groove = cq.Workplane("XY").polarArray(KNOB_D / 2 + 0.25, 0, 360, RIBS).circle(0.6).extrude(h - 2.4).translate((0, 0, -0.01))
    k = k.cut(groove)
    k = k.cut(cq.Workplane("XY").circle(NECK_ROOM[0] / 2).extrude(neck))
    # a ring-shaped hollow keeps the knob light and leaves a sleeve round the shaft
    ring = cq.Workplane("XY").circle(KNOB_D / 2 - 2.8).circle(NECK_ROOM[0] / 2 + 1.6).extrude(h - 3.0)
    k = k.cut(ring)
    bore = cq.Workplane("XY").circle(SHAFT_D / 2).extrude(reach)
    bore = bore.cut(cq.Workplane("XY").box(10, 10, 60, centered=(True, False, False)).translate((0, SHAFT_FLAT - SHAFT_D / 2, reach - flat)))
    k = k.cut(bore)
    cone = cq.Workplane("XY").workplane(offset=neck - 0.01).circle(SHAFT_D / 2 + 0.7).workplane(offset=0.8).circle(SHAFT_D / 2 - 0.1).loft()
    k = k.cut(cone)
    if not skirt:
        return k
    # the same inside, in a longer rim with a finer bevel
    rim = KNOB_D / 2 - 2.8
    out = cq.Workplane("XY").circle(KNOB_D / 2).extrude(h + skirt).faces(">Z").edges().chamfer(1.2).faces("<Z").edges().chamfer(0.2)
    out = out.cut(cq.Workplane("XY").polarArray(KNOB_D / 2 + 0.25, 0, 360, RIBS).circle(0.6).extrude(h - 2.4 + skirt).translate((0, 0, -0.01)))
    out = out.translate((0, 0, -skirt)).cut(cq.Workplane("XY").circle(rim).extrude(h - 0.5 + skirt).translate((0, 0, -skirt)))
    return out.union(k.intersect(cq.Workplane("XY").circle(rim).extrude(h - 0.5)))


def placed_knob(k):
    return k.rotate((0, 0, 0), (0, 1, 0), 90).translate((case.BODY_W + KNOB_GAP, KNOB_Y, KNOB_Z))


def ref_encoder(shaft=20.0):
    """board, encoder, sockets and plugs; device frame"""
    front = WALL_IN - STANDOFF
    h = PCB / 2
    s = bx(front - PCB_T, front, KNOB_Y - h, KNOB_Y + h, KNOB_Z - h, KNOB_Z + h)
    s = s.union(bx(front - PCB_T - CONNECTOR_H, front - PCB_T, KNOB_Y - h, KNOB_Y + h, KNOB_Z - 4, KNOB_Z + 4))
    s = s.union(encoder_space(ENC_BODY, front, front + ENC_H))
    s = s.union(across(KNOB_Y, KNOB_Z, 9.0, front, front + ENC_H + 7.0))
    s = s.union(across(KNOB_Y, KNOB_Z, 6.0, front, front + ENC_H + shaft))
    heads = None
    for sy in (-1, 1):
        for sz in (-1, 1):
            c = across(KNOB_Y + sy * HOLES, KNOB_Z + sz * HOLES, 4.0, front - PCB_T - 1.6, front - PCB_T)
            heads = c if heads is None else heads.union(c)
    plug = bx(front - PCB_T - CONNECTOR_H, front - PCB_T, KNOB_Y + h, KNOB_Y + h + PLUG, KNOB_Z - 4, KNOB_Z + 4)
    return s.union(heads).union(plug)


def main():
    out = os.path.join(HERE, "out")
    body = make_body()
    knobs = {n: make_knob(float(n)) for n in (15, 20)}
    enc = ref_encoder()
    vol, gap, bad = case.vol, case.gap, 0

    def check(name, v):
        nonlocal bad
        print("  %-52s %8.2f mm3  %s" % (name, v, "ok" if v < 0.5 else "CLASH"))
        bad += v >= 0.5

    check("body vs encoder board, screws and plug", vol(body, enc))
    for n, k in knobs.items():
        check("knob %d vs body" % n, vol(placed_knob(k), body))
        check("knob %d, pressed, vs body" % n, vol(placed_knob(k).translate((-0.5, 0, 0)), body))
    for version in ("2.8", "3.5-lcdwiki", "3.5-waveshare"):
        c = load(version)
        plate = c.place(c.make_plate())
        check(version + ": plate vs body", vol(plate, body))
        check(version + ": plate vs encoder", vol(plate, enc))
        check(version + ": reader vs encoder", vol(c.place(c.ref_nfc()), enc))
        way = max(max(vol(c.plate_going_in(c.make_plate(), a, b), s) for a, b in c.FIT_STEPS) for s in (body, enc))
        check(version + ": plate on its way in", way if way >= 0.05 else 0)
        print("     %.1f mm between the encoder board and the plate, %.1f mm to the reader"
              % (gap(plate, enc), gap(c.place(c.ref_nfc()), enc)))
    solids = body.solids().size()
    print("body: %d solid, valid %s; shaft %.0f mm from the front edge, %.0f mm above the base" % (solids, body.val().isValid(), KNOB_Y, KNOB_Z))
    for name, s in [("body_volume_knob", body)] + [("volume_knob_%d" % n, k.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, k.val().BoundingBox().zmax))) for n, k in knobs.items()]:
        cq.exporters.export(s, os.path.join(out, name + ".stl"), tolerance=0.02, angularTolerance=0.1)
        cq.exporters.export(s, os.path.join(out, name + ".step"))
        b = s.val().BoundingBox()
        print("  %s: %.1f x %.1f x %.1f" % (name, b.xlen, b.ylen, b.zlen))
    sys.exit(1 if bad or solids != 1 else 0)


if __name__ == "__main__":
    main()
