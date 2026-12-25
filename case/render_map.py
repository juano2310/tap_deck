"""A map of the printed parts: exploded view with numbered callouts and a legend."""
import math, os, sys
import numpy as np
import trimesh
import vtk
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import case as C

OUT, PL = os.path.join(HERE, "out"), os.path.join(HERE, "out", "placed")
FONTS = os.path.join(HERE, "..", "assets", "fonts")
N = np.array([0.0, -C.SA, C.CA])                    # out of the face


def to_device(p):
    """plate frame points (n x 3) -> device frame"""
    u, v, w = p[:, 0], p[:, 1], p[:, 2]
    return np.stack([C.T_ORIGIN[0] + u, C.T_ORIGIN[1] + v * C.CA - w * C.SA, C.T_ORIGIN[2] + v * C.SA + w * C.CA], axis=1)


def clip_at(u, v, w_top, toward):
    """one clip on the back of the plate, its hole on (u, v), its long end pointing at `toward`"""
    m = trimesh.load(os.path.join(OUT, "clip.stl"))
    p = m.vertices - np.array([C.CLIP_HOLE, C.CLIP_W / 2, 0.0])
    p = p * np.array([1.0, -1.0, -1.0])                               # turn it over (half turn about its length)
    a = math.atan2(toward[1] - v, toward[0] - u)
    rot = np.array([[math.cos(a), -math.sin(a), 0], [math.sin(a), math.cos(a), 0], [0, 0, 1]])
    p = p @ rot.T + np.array([u, v, w_top])
    return trimesh.Trimesh(to_device(p), m.faces, process=False)


def shifted(name, by):
    m = trimesh.load(os.path.join(PL, name + ".stl"))
    m.apply_translation(by)
    return m


def actor(mesh, rgb, spec=0.12, diffuse=0.8, ambient=0.3):
    pts = vtk.vtkPoints()
    for p in mesh.vertices: pts.InsertNextPoint(*p)
    cells = vtk.vtkCellArray()
    for f in mesh.faces:
        cells.InsertNextCell(3)
        for i in f: cells.InsertCellPoint(int(i))
    pd = vtk.vtkPolyData(); pd.SetPoints(pts); pd.SetPolys(cells)
    cl = vtk.vtkCleanPolyData(); cl.SetInputData(pd)
    n = vtk.vtkPolyDataNormals(); n.SetInputConnection(cl.GetOutputPort()); n.SetFeatureAngle(30); n.SplittingOn(); n.AutoOrientNormalsOn()
    mp = vtk.vtkPolyDataMapper(); mp.SetInputConnection(n.GetOutputPort())
    a = vtk.vtkActor(); a.SetMapper(mp)
    pr = a.GetProperty(); pr.SetColor(*rgb); pr.SetSpecular(spec); pr.SetSpecularPower(18); pr.SetDiffuse(diffuse); pr.SetAmbient(ambient)
    return a


BG = (0.914, 0.910, 0.886)
INK, LINE, MUTED, PAPER = (10, 10, 9), (90, 89, 84), (110, 109, 103), (242, 241, 236)
S = 2                                                     # draw at double size, then shrink: smooth lines


def view(actors, toward_camera, up, size, angle=24, zoom=1.0, shift=(0, 0)):
    """Render the actors, fitted to the frame. Returns the picture and a function world point -> pixel."""
    W, H = size
    ren = vtk.vtkRenderer(); ren.SetBackground(*BG)
    for a in actors: ren.AddActor(a)
    ren.AutomaticLightCreationOff()
    cam = ren.GetActiveCamera(); cam.SetFocalPoint(0, 0, 0); cam.SetPosition(*toward_camera); cam.SetViewUp(*up); cam.SetViewAngle(angle)
    ren.ResetCamera(); cam.Zoom(zoom)
    if shift != (0, 0):
        cam.SetWindowCenter(*shift)
    f = np.array(cam.GetFocalPoint()); t = np.array(toward_camera, float); t /= np.linalg.norm(t)
    right = np.cross(up, t); right /= np.linalg.norm(right)
    for d, inten in ((t * 0.6 + np.array(up) * 0.8 - right * 0.3, 0.95), (t * 0.5 + right * 0.9 + np.array(up) * 0.2, 0.5),
                     (-t * 0.3 + np.array(up) * 0.9, 0.3), (t * 0.9 - right * 0.4, 0.3)):
        l = vtk.vtkLight(); l.SetLightTypeToSceneLight(); l.SetPosition(*(f + d * 600)); l.SetFocalPoint(*f); l.SetIntensity(inten); l.SetPositional(False); ren.AddLight(l)
    rw = vtk.vtkRenderWindow(); rw.SetOffScreenRendering(1); rw.SetSize(W, H); rw.SetMultiSamples(8); rw.AddRenderer(ren)
    ren.ResetCameraClippingRange()
    try:
        basic = vtk.vtkRenderStepsPass(); p = vtk.vtkSSAOPass(); p.SetRadius(18); p.SetBias(0.5); p.SetKernelSize(128); p.BlurOn(); p.SetDelegatePass(basic); ren.SetPass(p)
    except Exception:
        pass
    rw.Render()
    w2i = vtk.vtkWindowToImageFilter(); w2i.SetInput(rw); w2i.Update()
    tmp = os.path.join(OUT, "img", "_map.png")
    wr = vtk.vtkPNGWriter(); wr.SetFileName(tmp); wr.SetInputConnection(w2i.GetOutputPort()); wr.Write()
    def screen(pt):
        c = vtk.vtkCoordinate(); c.SetCoordinateSystemToWorld(); c.SetValue(*[float(x) for x in pt])
        x, y = c.GetComputedDisplayValue(ren)
        return x, H - y
    pts = {}
    return Image.open(tmp).convert("RGB"), screen, rw           # keep rw alive while screen() is used


def badge(d, font, cx, cy, n, r=34):
    d.ellipse([(cx - r) * S, (cy - r) * S, (cx + r) * S, (cy + r) * S], fill=INK)
    d.text((cx * S, cy * S - 2 * S), "%d" % n, font=font, fill=PAPER, anchor="mm")


def annotate(img, marks, font, caption=None, cap_font=None):
    """marks: (number, pixel on the part, badge offset)"""
    W, H = img.size
    big = img.resize((W * S, H * S), Image.LANCZOS)
    d = ImageDraw.Draw(big)
    for n, (x, y), (dx, dy) in marks:
        bx, by = x + dx, y + dy
        d.line([(x * S, y * S), (bx * S, by * S)], fill=LINE, width=3 * S)
        d.ellipse([(x - 7) * S, (y - 7) * S, (x + 7) * S, (y + 7) * S], fill=INK)
        badge(d, font, bx, by, n)
    if caption:
        d.text((70 * S, 40 * S), caption, font=cap_font, fill=MUTED)
    return big.resize((W, H), Image.LANCZOS)


def main():
    PLATE_OUT, RAIL_OUT = 118.0, 160.0
    num = ImageFont.truetype(os.path.join(FONTS, "JetBrainsMono-Medium.ttf"), 34 * S)
    f_over = ImageFont.truetype(os.path.join(FONTS, "JetBrainsMono-Medium.ttf"), 28 * S)
    BODY, PLATE, RAIL, CLIP, TEST = (0.15, 0.15, 0.145), (0.30, 0.30, 0.29), (0.47, 0.47, 0.455), (1.0, 0.416, 0.239), (0.62, 0.615, 0.60)
    dev = lambda u, v, w, out=0.0: to_device(np.array([[u, v, w]]))[0] + N * out
    W = 1600

    # 1: how the parts stack up, seen from the front
    body = trimesh.load(os.path.join(PL, "body.stl"))
    plate = shifted("face_plate", N * PLATE_OUT)
    rail = shifted("card_rail", N * RAIL_OUT)
    test = trimesh.load(os.path.join(OUT, "usb_socket_test.stl"))
    test.apply_translation((-62.0, -30.0, 0.0))
    img, screen, keep = view([actor(body, BODY), actor(plate, PLATE), actor(rail, RAIL), actor(test, TEST)],
                             (-0.66, -0.60, 0.45), (0, 0, 1), (W, 1080), zoom=1.28)
    marks = [(1, screen((0.0, C.BODY_D * 0.62, C.Z_TOP * 0.55)), (-170, -60)),
             (2, screen(dev(C.PLATE_W * 0.47, C.PLATE_H * 0.90, 0, PLATE_OUT)), (-60, -150)),
             (3, screen(dev(C.RAIL_U1 - 8, (C.RAIL_V0 + C.RAIL_V1) / 2, C.RAIL_W_OUT, RAIL_OUT)), (120, 110)),
             (5, screen(test.centroid + np.array([0, 0, 9.0])), (-170, 10))]
    top = annotate(img, marks, num, "HOW THEY GO TOGETHER", f_over)

    # 2: the back of the face plate, with the six clips where they go
    plate0 = trimesh.load(os.path.join(PL, "face_plate.stl"))
    rail0 = trimesh.load(os.path.join(PL, "card_rail.stl"))
    centre = (C.NFC_UC, C.NFC_VC)
    clips = [clip_at(u, v, -(C.PLATE_T + C.NFC_BOSS_H), centre) for (u, v) in C.NFC_BOSSES]
    (u0, v0), (u1, v1) = C.RAIL_SCREWS
    clips += [clip_at(u0, v0, -C.PLATE_T, (u1, v1)), clip_at(u1, v1, -C.PLATE_T, (u0, v0))]
    U, V = np.array([1.0, 0, 0]), np.array([0.0, C.CA, C.SA])
    img, screen, keep = view([actor(plate0, PLATE), actor(rail0, RAIL)] + [actor(c, CLIP, ambient=0.5) for c in clips],
                             tuple(-N * 1.0 + U * 0.30 + V * 0.22), tuple(V), (W, 980), zoom=1.22)
    marks = [(2, screen(dev(C.PLATE_W * 0.22, C.PLATE_H * 0.14, -C.PLATE_T)), (110, 90)),
             (4, screen(clips[3].centroid), (0, -150)),
             (4, screen(clips[5].centroid), (-130, 110))]
    bottom = annotate(img, marks, num, "BACK OF THE FACE PLATE, CLIPS IN ORANGE", f_over)

    rows = [
        (1, "Body", "body.stl", "x1", "Stands on its base. No supports"),
        (2, "Face plate", "face_plate.stl", "x1", "Front face on the bed. Gets the UV print"),
        (3, "Card ledge", "card_rail.stl", "x1", "Front face on the bed. Fitted after UV printing"),
        (4, "Clip", "clip.stl", "x6", "4 hold the NFC reader, 2 back the ledge screws"),
        (5, "Socket test piece", "usb_socket_test.stl", "optional", "A piece of the body, to try the USB-C socket fit"),
    ]
    ROW, PAD, HEAD = 150, 70, 190
    sheet = Image.new("RGB", (W, HEAD + top.height + bottom.height + ROW * len(rows) + 70), tuple(int(c * 255) for c in BG))
    sheet.paste(top, (0, HEAD)); sheet.paste(bottom, (0, HEAD + top.height))
    big = sheet.resize((sheet.width * S, sheet.height * S), Image.LANCZOS)
    d = ImageDraw.Draw(big)
    f_title = ImageFont.truetype(os.path.join(FONTS, "Inter-Bold.otf"), 60 * S)
    f_name = ImageFont.truetype(os.path.join(FONTS, "Inter-Bold.otf"), 42 * S)
    f_mono = ImageFont.truetype(os.path.join(FONTS, "JetBrainsMono-Regular.ttf"), 30 * S)
    f_note = ImageFont.truetype(os.path.join(FONTS, "Inter-Regular.otf"), 32 * S)
    d.text((PAD * S, 50 * S), "PRINTED PARTS", font=f_over, fill=MUTED)
    d.text((PAD * S, 90 * S), "Tap Deck case", font=f_title, fill=INK)
    d.line([(PAD * S, (HEAD + top.height) * S), ((W - PAD) * S, (HEAD + top.height) * S)], fill=(190, 189, 182), width=2 * S)
    y0 = HEAD + top.height + bottom.height
    for i, (n, name, fn, qty, note) in enumerate(rows):
        y = y0 + i * ROW
        d.line([(PAD * S, y * S), ((W - PAD) * S, y * S)], fill=(190, 189, 182), width=2 * S)
        badge(d, num, PAD + 34, y + ROW / 2, n)
        d.text(((PAD + 100) * S, (y + 30) * S), name, font=f_name, fill=INK)
        d.text(((PAD + 100) * S, (y + 88) * S), note, font=f_note, fill=MUTED)
        d.text(((W - PAD) * S, (y + 36) * S), fn, font=f_mono, fill=INK, anchor="ra")
        d.text(((W - PAD) * S, (y + 86) * S), qty, font=f_mono, fill=MUTED, anchor="ra")
    out = big.resize(sheet.size, Image.LANCZOS)
    dest = os.path.join(OUT, "img", "parts_map.png")
    out.save(dest)
    print("wrote", dest, out.size)


if __name__ == "__main__":
    main()
