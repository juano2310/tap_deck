"""The body with a volume knob on its right side, and the knob, for Arduino's Modulino Knob (ABX00107).

The body is case.py's own, with a hole for the shaft and four posts for the knob's board. Everything else (face
plate, card ledge, display brackets) stays as it is. The board is held by its four holes with M3 screws, and lies
about parallel to the face plate, its row of four pads away from it. A straight pin header on the board's back, with
jumper wires on it, has more than 2 cm to everything else. Its size, holes, encoder and shaft are from Arduino's
drawing and 3D model of the board.

Run:  python3 volume_knob.py     -> out/body_volume_knob.*, out/volume_knob.*
"""
import importlib.util
import os
import sys

import cadquery as cq

import case

HERE = os.path.dirname(os.path.abspath(__file__))


def versions():
    """(name, case.py) of the two versions: their face plates go into the same body"""
    spec = importlib.util.spec_from_file_location("case_lcdwiki", os.path.join(HERE, "..", "..", "tapdeck-3.5-lcdwiki", "case", "case.py"))
    other = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(other)
    return (("Waveshare", case), ("LCDwiki", other))


# ---------------------------------------------------------------- parameters (mm)
KNOB_Y, KNOB_Z = 58.0, 43.0     # middle of the shaft: from the front edge, above the base
KNOB_D = 36.0
KNOB_GAP = 1.2                  # the inside of the knob to the wall, as calculated
KNOB_TOP = 1.8                  # plastic over the end of the shaft
SHAFT_D, SHAFT_FLAT = 6.15, 4.65      # 6 mm shaft with a flat, 4.5 mm across. Tight or loose? Change it here
NECK_HOLLOW = 11.0              # the hollow in the knob for the encoder's neck
RIBS = 60

PCB_L, PCB_S, PCB_T = 41.0, 25.36, 1.6
HOLES = (16.0, 8.0)             # its four 3.2 mm holes, from the middle of the shaft: along the board and across
PADS = 11.43                    # the row of four pads, from the middle
TURN = 60.0                     # the board's long side rises to the back, about like the face plate: this keeps the
                                # slopes under the posts clear of the board's sockets and its light
ENC_H = 4.52                    # the encoder's body on the board
NECK_D, NECK_END = 7.0, 11.52   # its smooth neck, and where that and the shaft end, from the board
SHAFT_END, FLAT_L = 19.52, 5.0  # the last 5 mm of the shaft have a flat, 4.5 mm across
STANDOFF = 5.4                  # board to wall
SHAFT_HOLE = 8.4

POST_D, POST_FREE = 6.0, 1.0    # the slope under a post starts this far from the board, clear of its small parts
SCREW_PILOT, SCREW_DEPTH = case.PILOT, 5.2    # M3 x 6 through the board: 4.4 mm of thread

REACH = SHAFT_END - STANDOFF - case.WALL - KNOB_GAP              # how much of the shaft is inside the knob
SITS = 1.9                      # where the inside really stops on the first one built: this far from the wall, not 1.2
SKIRT = 1.3                     # so the rim goes on by this much, and 0.6 stays free. Pressing takes 0.5
NECK_ROOM = NECK_END - STANDOFF - case.WALL - KNOB_GAP + 1.2     # pressing it moves it by up to 0.8

WALL_IN = case.BODY_W - case.WALL
FRONT = WALL_IN - STANDOFF    # the board's front


def bx(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def across(y, z, d, x0, x1):
    """a cylinder lying along X"""
    return cq.Workplane("YZ").center(y, z).circle(d / 2).extrude(x1 - x0).translate((x0, 0, 0))


def on_board(s):
    """from the board (middle of the shaft at 0,0; Y along it, -Z towards the pads; X = 0 its front) to the device"""
    return s.rotate((0, 0, 0), (1, 0, 0), TURN).translate((FRONT, KNOB_Y, KNOB_Z))


def spots():
    """the middles of the four holes, device frame"""
    out = []
    for sy in (-1, 1):
        for sz in (-1, 1):
            c = on_board(cq.Workplane("XY").box(0.1, 0.1, 0.1).translate((0, sy * HOLES[0], sz * HOLES[1]))).val().Center()
            out.append((c.y, c.z))
    return out


def posts():
    """Four round posts out of the wall, each with a slope of 45 degrees under it, so they print without support."""
    all_ = None
    length = STANDOFF + 0.5     # half a millimetre into the wall
    for y, z in spots():
        p = across(y, z, POST_D, FRONT, FRONT + length)
        face = cq.Workplane("YZ").center(y, z).circle(POST_D / 2).wires().val()
        slope = cq.Solid.extrudeLinear(face, [], cq.Vector(length - POST_FREE, 0, POST_FREE - length)).translate(cq.Vector(FRONT + POST_FREE, 0, 0))
        p = p.union(cq.Workplane(obj=slope))
        all_ = p if all_ is None else all_.union(p)
    for y, z in spots():
        all_ = all_.cut(across(y, z, SCREW_PILOT, FRONT - 1, FRONT + SCREW_DEPTH))
        cone = cq.Workplane("YZ").center(y, z).circle(SCREW_PILOT / 2 + 0.7).workplane(offset=0.7).circle(SCREW_PILOT / 2).loft()
        all_ = all_.cut(cone.translate((FRONT, 0, 0)))
    return all_


def make_body():
    b = case.make_body().union(posts())
    b = b.cut(across(KNOB_Y, KNOB_Z, SHAFT_HOLE, WALL_IN - 0.01, case.BODY_W + 1))
    ease = (cq.Workplane("YZ").center(KNOB_Y, KNOB_Z).circle(SHAFT_HOLE / 2).workplane(offset=0.6)
            .circle(SHAFT_HOLE / 2 + 0.6).loft().translate((case.BODY_W - 0.6, 0, 0)))
    return b.cut(ease)


def make_knob():
    """Prints top down. z = 0 is the side of the inside that faces the wall; the rim goes on below it, by SKIRT."""
    h, flat = REACH + KNOB_TOP, FLAT_L - 0.3
    k = cq.Workplane("XY").circle(KNOB_D / 2).extrude(h + SKIRT).faces(">Z").edges().chamfer(1.2).faces("<Z").edges().chamfer(0.2)
    k = k.cut(cq.Workplane("XY").polarArray(KNOB_D / 2 + 0.25, 0, 360, RIBS).circle(0.6).extrude(h - 2.4 + SKIRT).translate((0, 0, -0.01)))
    k = k.translate((0, 0, -SKIRT))
    k = k.cut(cq.Workplane("XY").circle(KNOB_D / 2 - 2.8).extrude(SKIRT).translate((0, 0, -SKIRT)))
    k = k.cut(cq.Workplane("XY").circle(NECK_HOLLOW / 2).extrude(NECK_ROOM))
    # a ring-shaped hollow keeps the knob light and leaves a sleeve round the shaft
    k = k.cut(cq.Workplane("XY").circle(KNOB_D / 2 - 2.8).circle(NECK_HOLLOW / 2 + 1.6).extrude(h - 3.0))
    bore = cq.Workplane("XY").circle(SHAFT_D / 2).extrude(REACH)
    bore = bore.cut(cq.Workplane("XY").box(10, 10, 60, centered=(True, False, False)).translate((0, SHAFT_FLAT - SHAFT_D / 2, REACH - flat)))
    cone = cq.Workplane("XY").workplane(offset=NECK_ROOM - 0.01).circle(SHAFT_D / 2 + 0.7).workplane(offset=0.8).circle(SHAFT_D / 2 - 0.1).loft()
    return k.cut(bore).cut(cone)


def placed_knob(k):
    return k.rotate((0, 0, 0), (0, 1, 0), 90).translate((case.BODY_W + SITS, KNOB_Y, KNOB_Z))


def ref_board():
    """board, encoder, sockets, chip and screws, and apart from it the header with its plugs; device frame"""
    box = lambda x0, x1, y0, y1, z0, z1: bx(x0, x1, y0, y1, z0, z1)
    s = cq.Workplane("YZ").rect(PCB_L, PCB_S).extrude(-PCB_T).edges("|X").fillet(4.4)
    s = s.union(box(0, ENC_H, -8.9, 8.9, -7.6, 7.6))                              # the encoder with its tabs
    for y in (-1, 1):
        s = s.union(box(0, 3.0, min(y * 15, y * 20), max(y * 15, y * 20), -3.0, 3.0))   # the two sockets
    s = s.union(box(0, 1.0, -11.9, -8.6, -10.9, -7.6))                            # the chip
    s = s.union(cq.Workplane("YZ").circle(NECK_D / 2).extrude(NECK_END)).union(cq.Workplane("YZ").circle(3.0).extrude(SHAFT_END))
    s = s.union(box(0, 1.8, -5.1, 5.1, -PADS - 1.1, -PADS + 1.1))                 # the ends of the pins, soldered
    for sy in (-1, 1):
        for sz in (-1, 1):
            s = s.union(cq.Workplane("YZ").center(sy * HOLES[0], sz * HOLES[1]).circle(3.0).extrude(-2.6).translate((-PCB_T, 0, 0)))
    header = box(-PCB_T - 2.54 - 14 - 5, -PCB_T, -5.1, 5.1, -PADS - 1.3, -PADS + 1.3)   # 5 mm for the wires to bend
    return on_board(s), on_board(header)


def main():
    out = os.path.join(HERE, "out")
    body, knob = make_body(), make_knob()
    enc, header = ref_board()
    vol, gap, bad = case.vol, case.gap, 0

    def check(name, v):
        nonlocal bad
        print("  %-52s %8.2f mm3  %s" % (name, v, "ok" if v < 0.5 else "CLASH"))
        bad += v >= 0.5

    placed = placed_knob(knob)
    check("body vs board and screws", vol(body, enc))
    check("body vs header and plugs", vol(body, header))
    check("knob vs body", vol(placed, body))
    check("knob, pressed, vs body", vol(placed.translate((-0.5, 0, 0)), body))
    neck = across(KNOB_Y, KNOB_Z, NECK_D, FRONT, FRONT + NECK_END)
    check("knob, pressed, vs the encoder's neck", vol(placed.translate((-0.8, 0, 0)), neck))
    for version, c in versions():
        plate, reader, display = c.place(c.make_plate()), c.place(c.ref_nfc()), c.ref_board()
        brackets = c.place(c.placed_brackets().union(c.screw_heads())) if hasattr(c, "placed_brackets") else None
        for name, part in (("board", enc), ("header", header)):
            check("%s: plate vs %s" % (version, name), vol(plate, part))
            check("%s: reader vs %s" % (version, name), vol(reader, part))
            check("%s: display vs %s" % (version, name), max(vol(c.place(d), part) for d in display))
            if brackets:
                check("%s: brackets vs %s" % (version, name), vol(brackets, part))
            way = max(vol(c.plate_going_in(c.make_plate(), a, b), part) for a, b in c.FIT_STEPS)
            check("%s: plate on its way in vs %s" % (version, name), way if way >= 0.05 else 0)
        way = max(vol(c.plate_going_in(c.make_plate(), a, b), body) for a, b in c.FIT_STEPS)
        check("%s: plate on its way in vs body" % version, way if way >= 0.05 else 0)
        print("     to the plate %.1f mm (board) and %.1f (header), to the reader %.1f and %.1f"
              % (gap(plate, enc), gap(plate, header), gap(reader, enc), gap(reader, header)))
    solids = body.solids().size()
    print("body: %d solid, valid %s; %.1f mm of the shaft in the knob, which stands %.1f mm off the side"
          % (solids, body.val().isValid(), REACH, SITS + REACH + KNOB_TOP))
    top = knob.val().BoundingBox().zmax
    for name, s in (("body_volume_knob", body), ("volume_knob", knob.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, top)))):
        cq.exporters.export(s, os.path.join(out, name + ".stl"), tolerance=0.02, angularTolerance=0.1)
        cq.exporters.export(s, os.path.join(out, name + ".step"))
        b = s.val().BoundingBox()
        print("  %s: %.1f x %.1f x %.1f, %d solid" % (name, b.xlen, b.ylen, b.zlen, s.solids().size()))
    sys.exit(1 if bad or solids != 1 else 0)


if __name__ == "__main__":
    main()
