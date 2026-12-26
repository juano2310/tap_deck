"""The face plate seen square on from behind, bare and with the display, brackets and reader fitted, with labels.

    python3 render_back.py        # writes ../docs/img/plate_back.png (run case.py first: it makes the meshes)
"""
import os, sys
import vtk
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import case as C
from render import actor

FONT = os.path.join(HERE, "..", "..", "assets", "fonts", "Inter-Medium.otf")
SIZE = (1500, 1300)
BG = (0.914, 0.910, 0.886)


def shot(actors, labels):
    """render from straight behind the plate; returns the picture and where each labelled point landed on it"""
    ren = vtk.vtkRenderer(); ren.SetBackground(*BG); ren.AutomaticLightCreationOff()
    for a in actors:
        ren.AddActor(a)
    c = C.to_device(C.PLATE_W / 2, C.PLATE_H / 2, 0)
    n = (0, -C.SA, C.CA)                                  # out of the front of the plate
    cam_pos = tuple(c[i] - n[i] * 520 for i in range(3))  # so the camera sits behind it
    for off, inten in (((-260, 0, 330), 0.62), ((240, 0, -160), 0.22)):          # from the upper left, so raised parts cast a shade
        l = vtk.vtkLight(); l.SetLightTypeToSceneLight(); l.SetPosition(*(cam_pos[i] + off[i] for i in range(3))); l.SetFocalPoint(*c); l.SetIntensity(inten); l.SetPositional(False); ren.AddLight(l)
    rw = vtk.vtkRenderWindow(); rw.SetOffScreenRendering(1); rw.SetSize(*SIZE); rw.SetMultiSamples(8); rw.AddRenderer(ren)
    cam = ren.GetActiveCamera(); cam.SetPosition(*cam_pos); cam.SetFocalPoint(*c); cam.SetViewUp(0, C.CA, C.SA); cam.SetViewAngle(17)
    ren.ResetCameraClippingRange()
    basic = vtk.vtkRenderStepsPass(); s = vtk.vtkSSAOPass(); s.SetRadius(14); s.SetBias(0.5); s.SetKernelSize(128); s.BlurOn(); s.SetDelegatePass(basic); ren.SetPass(s)
    rw.Render()
    w2i = vtk.vtkWindowToImageFilter(); w2i.SetInput(rw); w2i.Update()
    path = os.path.join(HERE, "out", "img", "_back.png")
    wr = vtk.vtkPNGWriter(); wr.SetFileName(path); wr.SetInputConnection(w2i.GetOutputPort()); wr.Write()
    spots = []
    for text, (u, v, w), side in labels:
        co = vtk.vtkCoordinate(); co.SetCoordinateSystemToWorld(); co.SetValue(*C.to_device(u, v, w))
        x, y = co.GetComputedDisplayValue(ren)
        spots.append((text, x, SIZE[1] - y, side))
    return Image.open(path).convert("RGB"), spots


def annotate(img, spots, title):
    """labels in a column down each side, each with a line to its point"""
    pad = 330
    out = Image.new("RGB", (img.width + 2 * pad, img.height), tuple(int(v * 255) for v in BG))
    out.paste(img, (pad, 0))
    d = ImageDraw.Draw(out)
    font, big = ImageFont.truetype(FONT, 25), ImageFont.truetype(FONT, 34)
    d.text((40, 30), title, fill=(20, 20, 20), font=big)
    for side in ("left", "right"):
        col = sorted([s for s in spots if s[3] == side], key=lambda s: s[2])
        ys = [s[2] for s in col]
        for i in range(1, len(ys)):                       # keep the labels from sitting on each other
            ys[i] = max(ys[i], ys[i - 1] + 78)
        for (text, x, y, _), ly in zip(col, ys):
            x += pad
            lines = text.split("\\n")
            wmax = max(d.textlength(t, font=font) for t in lines)
            tx = 30 if side == "left" else out.width - 30 - wmax
            for k, t in enumerate(lines):
                d.text((tx, ly - 16 + k * 30), t, fill=(20, 20, 20), font=font)
            ex = tx + wmax + 12 if side == "left" else tx - 12
            d.line([(ex, ly), (x, y)], fill=(230, 90, 40), width=3)
            d.ellipse([x - 7, y - 7, x + 7, y + 7], fill=(230, 90, 40))
    return out


if __name__ == "__main__":
    grey = dict(diffuse=0.75, ambient=0.16, spec=0.05)
    plate = lambda: actor("face_plate", (0.58, 0.58, 0.56), **grey)
    back = -C.PLATE_T
    # seen from behind, the screen is on the right and the card side on the left
    bs = sorted(C.BRACKET_SCREWS)
    bare = [
        ("Pocket for the display glass,\\nwith the screen window", (C.MOD_U + 14, C.MOD_V + 12, -C.WIN_LAND), "right"),
        ("4 posts for the two brackets\\n(M3 x 6 into each)", (bs[3][0], bs[3][1], C.POST_W), "right"),
        ("", (bs[1][0], bs[1][1], C.POST_W), "right"),
        ("Screw block: an M3 x 12\\ncomes up from the base", (C.FIX_U[0], C.FIX_V[0] + 5, -C.FIX_DEPTH + 4), "right"),
        ("9 teeth that hook under\\nthe body's top edge", (C.PLATE_W / 2 + 36, C.PLATE_H + 0.8, back), "left"),
        ("2 posts for the card reader\\n(M3 x 6 into each)", (C.NFC_BOSSES[0][0], C.NFC_BOSSES[0][1], back - C.NFC_PAD), "left"),
        ("2 corner guides\\nfor the reader", (C.NFC_U0 + 1, C.NFC_V0 + C.NFC_H - 1, back - C.NFC_PAD), "left"),
        ("2 holes for the card\\nledge's pegs and screws", (C.RAIL_SCREWS[1][0], C.RAIL_SCREWS[1][1], back - C.RAIL_SEAT), "left"),
        ("Screw block", (C.FIX_U[1], C.FIX_V[0] + 5, -C.FIX_DEPTH + 4), "left"),
    ]
    img, spots = shot([plate()], bare)
    a = annotate(img, [s for s in spots if s[0]], "Waveshare face plate from behind, as printed")
    fitted = [
        ("Display module, USB-C\\nat the bottom", (C.MOD_U, C.MOD_V, C.PCB_BACK_W), "right"),
        ("Bracket over the two upper posts\\nof the module (two M2 x 6)", (C.MOD_U + 10, C.MOD_V + 36, C.POST_W - C.BRACKET_T), "right"),
        ("Bracket over the two\\nlower posts", (C.MOD_U + 10, C.MOD_V - 36, C.POST_W - C.BRACKET_T), "right"),
        ("PN532 card reader,\\nparts facing you", (C.NFC_UC, C.NFC_VC, back - C.NFC_PAD - C.NFC_T), "left"),
        ("Card ledge, fitted\\nfrom the front", (C.RAIL_SCREWS[1][0], C.RAIL_SCREWS[1][1], back - C.RAIL_SEAT), "left"),
    ]
    parts = [plate(), actor("card_rail", (0.42, 0.42, 0.40), **grey), actor("glass", (0.05, 0.05, 0.06), spec=0.6),
             actor("board", (0.10, 0.24, 0.46), ambient=0.2, diffuse=0.7, spec=0.05), actor("pn532", (0.60, 0.10, 0.09), ambient=0.2, diffuse=0.7, spec=0.05),
             actor("brackets", (0.90, 0.42, 0.16), ambient=0.2, diffuse=0.7, spec=0.05)]
    img, spots = shot(parts, fitted)
    b = annotate(img, spots, "With the display, its two brackets and the reader fitted")
    both = Image.new("RGB", (a.width, a.height + b.height), (255, 255, 255))
    both.paste(a, (0, 0)); both.paste(b, (0, a.height))
    dst = os.path.join(HERE, "..", "docs", "img", "plate_back.png")
    both.save(dst)
    print("wrote", os.path.normpath(dst), both.size)
