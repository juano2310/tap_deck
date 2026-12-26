"""Will this part print without supports, the way it stands in its STL?

It goes through the part one layer at a time, as the printer does, and asks of every layer: which
bits of it have nothing under them? A bit that leans out a little over the layer below is fine. A
bit that starts in mid-air is only fine if it is a short bridge between two supports.

    python printcheck.py part.stl [layer height]

For every unsupported bit it works out the reach: how far its plastic is from the nearest place it
is held. A flat roof 6 mm wide held on both sides has a reach of 3 mm. A strand 100 mm long held
only at its ends has a reach of 50 mm, and will sag.
"""
import sys
import numpy as np
import trimesh
from shapely.geometry import MultiPolygon, Polygon, Point
from shapely.ops import unary_union

MAX_OVERHANG = 55.0      # degrees from upright that a wall may lean without support
MAX_REACH = 6.0          # mm: half the longest bridge allowed (12 mm between supports)
SLIVER = 0.12            # ignore unsupported strips thinner than this, mm


def _polys(g):
    if g is None or g.is_empty:
        return []
    if isinstance(g, Polygon):
        return [g]
    return [p for p in getattr(g, "geoms", []) if isinstance(p, Polygon)]


def layers(mesh, h):
    z0, z1 = mesh.bounds[0][2], mesh.bounds[1][2]
    zs = np.arange(z0 + h / 2, z1, h)
    secs = mesh.section_multiplane(plane_origin=[0, 0, 0], plane_normal=[0, 0, 1], heights=zs)
    out = []
    for z, s in zip(zs, secs):
        if s is None:
            out.append((z, Polygon()))
            continue
        T = s.metadata.get("to_3D", np.eye(4)) if hasattr(s, "metadata") else np.eye(4)
        polys = []
        for p in s.polygons_full:
            if p is None or p.is_empty:
                continue
            # put the section back in the part's own x, y
            ext = [(T[0, 0] * x + T[0, 1] * y + T[0, 3], T[1, 0] * x + T[1, 1] * y + T[1, 3]) for x, y in p.exterior.coords]
            holes = [[(T[0, 0] * x + T[0, 1] * y + T[0, 3], T[1, 0] * x + T[1, 1] * y + T[1, 3]) for x, y in r.coords] for r in p.interiors]
            q = Polygon(ext, holes).buffer(0)
            if not q.is_empty:
                polys.append(q)
        out.append((z, unary_union(polys) if polys else Polygon()))
    return out


def check(mesh, h=0.2, max_overhang=MAX_OVERHANG, max_reach=MAX_REACH):
    """Returns a list of trouble spots: dicts with z0, z1, reach, box, floating."""
    step = h * np.tan(np.radians(max_overhang)) + 0.03
    found = []
    prev = None
    for z, cur in layers(mesh, h):
        if prev is not None and not cur.is_empty:
            held = prev.buffer(step)
            loose = cur.difference(held).buffer(-SLIVER / 2).buffer(SLIVER / 2)
            for u in _polys(loose):
                if u.area < 0.15:
                    continue
                anchors = u.boundary.intersection(held.buffer(0.06))
                if anchors.is_empty:
                    reach, floating = float("inf"), True
                else:
                    pts = [Point(c) for c in u.exterior.coords]
                    pts += [u.representative_point(), u.centroid]
                    b = u.bounds
                    if (b[2] - b[0]) * (b[3] - b[1]) > 20:           # a wide patch: look inside it too
                        for x in np.arange(b[0], b[2], 1.0):
                            for y in np.arange(b[1], b[3], 1.0):
                                p = Point(x, y)
                                if u.contains(p):
                                    pts.append(p)
                    reach, floating = max(p.distance(anchors) for p in pts), False
                if reach > max_reach:
                    found.append(dict(z=float(z), reach=reach, floating=floating, box=u.bounds, area=u.area))
        prev = cur
    # merge neighbours in height into spots
    spots = []
    for f in found:
        for s in spots:
            close = f["z"] - s["z1"] <= 2.5 * h + 1e-6 and not (f["box"][0] > s["box"][2] + 3 or f["box"][2] < s["box"][0] - 3 or f["box"][1] > s["box"][3] + 3 or f["box"][3] < s["box"][1] - 3)
            if close:
                s["z1"] = f["z"]
                s["reach"] = max(s["reach"], f["reach"])
                s["floating"] |= f["floating"]
                s["layers"] += 1
                s["box"] = (min(s["box"][0], f["box"][0]), min(s["box"][1], f["box"][1]), max(s["box"][2], f["box"][2]), max(s["box"][3], f["box"][3]))
                break
        else:
            spots.append(dict(z0=f["z"], z1=f["z"], reach=f["reach"], floating=f["floating"], box=f["box"], layers=1))
    return spots


def report(name, spots):
    if not spots:
        print("  %-22s every layer is held by the one below, or bridges no more than %.0f mm" % (name, 2 * MAX_REACH))
    for s in spots:
        b = s["box"]
        how = "starts in mid-air" if s["floating"] else "reaches %.0f mm from where it is held" % s["reach"]
        print("  %-22s PRINT PROBLEM at height %.1f to %.1f mm (%d layers), x %.0f..%.0f, y %.0f..%.0f: %s" % (name, s["z0"], s["z1"], s["layers"], b[0], b[2], b[1], b[3], how))
    return len(spots)


if __name__ == "__main__":
    m = trimesh.load(sys.argv[1])
    h = float(sys.argv[2]) if len(sys.argv) > 2 else 0.2
    sys.exit(1 if report(sys.argv[1].split("/")[-1], check(m, h)) else 0)
