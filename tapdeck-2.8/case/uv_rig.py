"""A small prop that keeps the face plate level, face up, for UV printing. Fits all three versions.

The plate stands on its own two screw blocks near the bottom edge. The prop goes under the top edge and
is as high as the blocks are. A lip behind the plate's teeth shows how far it goes in.

Run:  python3 uv_rig.py     -> out/uv_rig.stl, out/uv_rig.step
"""
import os
import sys

import cadquery as cq

from volume_knob import load

U = (68.0, 118.0)   # along the plate's top edge, clear of the display's posts on every version
DEEP = 12.0         # how far it reaches under the plate
LIP_T = 2.4
LIP_H = 2.0         # the lip stays 1 mm under the plate's face

VERSIONS = ("2.8", "3.5-lcdwiki", "3.5-waveshare")
case = load("2.8")
SEAT = case.FIX_DEPTH - case.PLATE_T       # back of the plate to the foot of its screw blocks
EDGE = case.PLATE_H + case.TONGUE + 0.3    # just past the teeth


def make_rig():
    r = case.box(U[0], U[1], case.PLATE_H - DEEP, EDGE + LIP_T, 0, SEAT)
    r = r.union(case.box(U[0], U[1], EDGE, EDGE + LIP_T, SEAT - 0.1, SEAT + LIP_H))
    return r.edges("|Z").edges("<Y or >Y").fillet(1.0)


def main():
    rig, bad = make_rig(), 0
    for v in VERSIONS:
        c = load(v)
        plate = c.make_plate().translate((0, 0, SEAT + c.PLATE_T))
        clash = c.vol(plate, rig)
        low = plate.val().BoundingBox().zmin
        on_prop = c.vol(plate.translate((0, 0, -0.1)), rig) / 0.1
        feet = plate.intersect(c.box(-5, c.PLATE_W + 5, -5, c.PLATE_H + 5, -0.05, 0.1))
        on_bed = feet.val().Volume() / 0.1
        fb = feet.val().BoundingBox()
        # stands by itself when its weight is between the feet and the prop
        y = plate.val().Center().y
        ok = clash < 0.05 and abs(low) < 0.001 and on_prop > 200 and on_bed > 5 and fb.ymax < y < c.PLATE_H - DEEP
        bad += not ok
        print("%-14s overlap %.2f mm3; stands on %.0f mm2 of its blocks (%.1f to %.1f mm up the plate) and %.0f mm2 of the prop; weight at %.0f mm  %s"
              % (v, clash, on_bed, fb.ymin, fb.ymax, on_prop, y, "ok" if ok else "BAD"))
    b = rig.val().BoundingBox()
    print("prop %.1f x %.1f x %.1f, %d solid" % (b.xlen, b.ylen, b.zlen, rig.solids().size()))
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")
    rig = rig.translate((-U[0], -(case.PLATE_H - DEEP), 0))
    cq.exporters.export(rig, os.path.join(out, "uv_rig.stl"), tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(rig, os.path.join(out, "uv_rig.step"))
    sys.exit(1 if bad or rig.solids().size() != 1 else 0)


if __name__ == "__main__":
    main()
