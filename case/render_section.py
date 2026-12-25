"""Cross-sections through the top of the body, where the frame hangs over the opening.

    python render_section.py                 # out/img/top_section.png: through a tooth pocket, and between pockets
    python render_section.py old_body.stl    # adds an earlier body on the left, for comparison

A dot marks every place where a layer starts with nothing under it. Over a tooth pocket that is a
short bridge, the width of the pocket (a ring). Along the whole top it is a print failure (red).
"""
import os, sys
import numpy as np, trimesh
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Polygon as MP
from shapely.geometry import Polygon
import case as C

BG, FG, MUTED, RED = "#0A0A09", "#F2F1EC", "#8E8D86", "#E5484D"
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "out")


def section(mesh, x):
    s = mesh.section(plane_origin=[x, 0, 0], plane_normal=[1, 0, 0])
    polys = sorted((Polygon([(q[1], q[2]) for q in e]).buffer(0) for e in s.discrete), key=lambda p: -p.area)
    out = polys[0]
    for p in polys[1:]:
        out = out.difference(p) if out.contains(p.representative_point()) else out.union(p)
    return out


def hanging(poly, zmin):
    """Corners of the section that are lower than the outline on both sides of them: plastic that starts in mid-air."""
    pts = np.array(poly.simplify(0.02).exterior.coords)[:-1]
    n, found = len(pts), []
    for i in range(n):
        a, b, c = pts[i - 1], pts[i], pts[(i + 1) % n]
        if b[1] > zmin and b[1] < a[1] - 0.01 and b[1] < c[1] - 0.01:
            # only a corner with plastic above it counts (a notch in the top surface does not)
            if poly.contains(Polygon([(b[0] - 0.05, b[1] + 0.05), (b[0] + 0.05, b[1] + 0.05), (b[0], b[1] + 0.15)]).centroid):
                found.append(b)
    return found


def draw(ax, title, mesh, x, note, failed=False):
    g = section(mesh, x)
    for p in getattr(g, "geoms", [g]):
        ax.add_patch(MP(np.array(p.exterior.coords), closed=True, fc="#3A3A37", ec=FG, lw=1.1))
        for r in p.interiors:
            ax.add_patch(MP(np.array(r.coords), closed=True, fc=BG, ec=FG, lw=1.1))
        for h in hanging(p, 85):
            if failed:
                ax.plot(h[0], h[1], "o", color=RED, ms=9, zorder=5)
            else:
                ax.plot(h[0], h[1], "o", mfc="none", mec=FG, mew=1.4, ms=11, zorder=5)
    ax.set_xlim(58, 100); ax.set_ylim(74, 112); ax.set_aspect("equal"); ax.axis("off")
    ax.set_title(title.upper(), color=FG, fontsize=12, family="monospace", loc="left", pad=8)
    ax.text(58.5, 75, note, color=MUTED, fontsize=9.5, family="monospace", va="bottom", linespacing=1.5)
    ax.annotate("", xy=(60, 110), xytext=(60, 101), arrowprops=dict(arrowstyle="->", color=MUTED))
    ax.text(61.2, 105.5, "layers\ngo up", color=MUTED, fontsize=9, family="monospace", va="center")


def main():
    new = trimesh.load(os.path.join(OUT, "body.stl"))
    xm = C.BODY_W / 2
    panels = [("Through a tooth pocket", new, xm, "the lip bridges %.0f mm\nacross each pocket" % (C.TOOTH_W + 0.8)),
              ("Between pockets", new, xm + C.TOOTH_PITCH / 2, "solid: every layer sits\non the one below")]
    if len(sys.argv) > 1:
        panels.insert(0, ("As printed", trimesh.load(sys.argv[1]), xm, "two edges start in mid-air\nalong the whole top", True))
        panels[1] = ("Fixed: tooth pocket",) + panels[1][1:]
        panels[2] = ("Fixed: between pockets",) + panels[2][1:]
    fig, axs = plt.subplots(1, len(panels), figsize=(4.6 * len(panels), 5.4), facecolor=BG)
    for ax, p in zip(axs, panels):
        draw(ax, *p)
    path = os.path.join(OUT, "img", "top_section_compare.png" if len(sys.argv) > 1 else "top_section.png")
    fig.savefig(path, dpi=120, facecolor=BG, bbox_inches="tight")
    print("wrote", path)


if __name__ == "__main__":
    main()
