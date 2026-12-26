"""Offscreen renders of the placed case meshes (VTK)."""
import os, sys, math
import vtk

HERE = os.path.dirname(os.path.abspath(__file__))
PL = os.path.join(HERE, "out", "placed")

def actor(name, rgb, spec=0.25, power=18, diffuse=0.85, ambient=0.25, opacity=1.0):
    r = vtk.vtkSTLReader(); r.SetFileName(os.path.join(PL, name + ".stl")); r.Update()
    n = vtk.vtkPolyDataNormals(); n.SetInputConnection(r.GetOutputPort()); n.SetFeatureAngle(30); n.SplittingOn(); n.Update()
    m = vtk.vtkPolyDataMapper(); m.SetInputConnection(n.GetOutputPort())
    a = vtk.vtkActor(); a.SetMapper(m)
    p = a.GetProperty(); p.SetColor(*rgb); p.SetSpecular(spec); p.SetSpecularPower(power); p.SetDiffuse(diffuse); p.SetAmbient(ambient); p.SetOpacity(opacity)
    return a

def textured_quad(corners, png):
    """corners: 4 device-frame points, order: bottom-left, bottom-right, top-right, top-left"""
    pts = vtk.vtkPoints()
    for c in corners: pts.InsertNextPoint(*c)
    quad = vtk.vtkCellArray(); quad.InsertNextCell(4)
    for i in range(4): quad.InsertCellPoint(i)
    tc = vtk.vtkFloatArray(); tc.SetNumberOfComponents(2)
    for uv in ((0, 0), (1, 0), (1, 1), (0, 1)): tc.InsertNextTuple(uv)
    pd = vtk.vtkPolyData(); pd.SetPoints(pts); pd.SetPolys(quad); pd.GetPointData().SetTCoords(tc)
    rd = vtk.vtkPNGReader(); rd.SetFileName(png); rd.Update()
    tx = vtk.vtkTexture(); tx.SetInputConnection(rd.GetOutputPort()); tx.InterpolateOn(); tx.MipmapOn()
    m = vtk.vtkPolyDataMapper(); m.SetInputData(pd)
    a = vtk.vtkActor(); a.SetMapper(m); a.SetTexture(tx)
    p = a.GetProperty(); p.SetAmbient(0.95); p.SetDiffuse(0.1); p.SetSpecular(0.0); p.LightingOff()
    return a

def render(path, actors, cam_pos, focal, size=(1600, 1200), bg=(0.914, 0.910, 0.886), view_angle=22, ssao=True):
    ren = vtk.vtkRenderer(); ren.SetBackground(*bg)
    for a in actors: ren.AddActor(a)
    # ground
    ren.AutomaticLightCreationOff()
    def light(pos, inten, col=(1, 1, 1)):
        l = vtk.vtkLight(); l.SetLightTypeToSceneLight(); l.SetPosition(*pos); l.SetFocalPoint(*focal); l.SetIntensity(inten); l.SetColor(*col); l.SetPositional(False); ren.AddLight(l)
    light((-200, -400, 500), 0.95)
    light((500, -250, 200), 0.55)
    light((0, 300, 400), 0.35)
    light((80, -500, 40), 0.30)
    rw = vtk.vtkRenderWindow(); rw.SetOffScreenRendering(1); rw.SetSize(*size); rw.SetMultiSamples(8); rw.AddRenderer(ren)
    cam = ren.GetActiveCamera(); cam.SetPosition(*cam_pos); cam.SetFocalPoint(*focal); cam.SetViewUp(0, 0, 1); cam.SetViewAngle(view_angle)
    ren.ResetCameraClippingRange()
    if ssao:
        try:
            basic = vtk.vtkRenderStepsPass(); s = vtk.vtkSSAOPass(); s.SetRadius(18); s.SetBias(0.5); s.SetKernelSize(128); s.BlurOn(); s.SetDelegatePass(basic)
            ren.SetPass(s)
        except Exception as e:
            print("no ssao", e)
    rw.Render()
    w2i = vtk.vtkWindowToImageFilter(); w2i.SetInput(rw); w2i.Update()
    wr = vtk.vtkPNGWriter(); wr.SetFileName(path); wr.SetInputConnection(w2i.GetOutputPort()); wr.Write()
    print("wrote", path)

def quad(C, u0, u1, v0, v1, w):
    return [C.to_device(u0, v0, w), C.to_device(u1, v0, w), C.to_device(u1, v1, w), C.to_device(u0, v1, w)]

def lit_quad(corners, png, like):
    a = textured_quad(corners, png)
    p = a.GetProperty(); p.LightingOn(); p.SetColor(1, 1, 1)
    q = like.GetProperty(); p.SetAmbient(q.GetAmbient()); p.SetDiffuse(q.GetDiffuse()); p.SetSpecular(q.GetSpecular()); p.SetSpecularPower(q.GetSpecularPower())
    return a

if __name__ == "__main__":
    sys.path.insert(0, HERE)
    import case as C
    from PIL import Image
    IMG = os.path.join(HERE, "out", "img")
    DEMO = os.path.join(HERE, "..", "..", "assets", "demo")
    os.makedirs(IMG, exist_ok=True)
    screens = sys.argv[1] if len(sys.argv) > 1 else "/tmp/ui"
    H = C.PLATE_H
    top = H - C.CARD_V1

    def scene_for(finish):
        """finish: 'black' or 'white' matte print"""
        if finish == "black":
            plate_c, body_c, art, look = (0.085, 0.085, 0.082), (0.105, 0.105, 0.10), "face_art.png", dict(diffuse=0.85, ambient=0.25, spec=0.18)
        else:
            plate_c, body_c, art, look = (0.90, 0.895, 0.875), (0.88, 0.875, 0.855), "face_art_light.png", dict(diffuse=0.42, ambient=0.36, spec=0.05)
        body, plate, rail = actor("body", body_c, **look), actor("face_plate", plate_c, **look), actor("card_rail", plate_c, **look)
        glass = actor("glass", (0.02, 0.02, 0.022), spec=0.9, power=60)
        card = actor("card", (0.05, 0.05, 0.05), spec=0.1)
        # UV artwork as lit patches the colour of the plate
        img = Image.open(os.path.join(IMG, art)).convert("RGBA")
        k = img.width / C.PLATE_W
        base = Image.new("RGBA", img.size, tuple(int(c * 255) for c in plate_c) + (255,))
        base.alpha_composite(img)
        patches = []
        import artwork
        zones = artwork.text_boxes()
        for i, (u0, u1, y0, y1) in enumerate(zones):
            fn = os.path.join(IMG, "_patch_%s%d.png" % (finish, i))
            base.crop((int(u0 * k), int(y0 * k), int(u1 * k), int(y1 * k))).convert("RGB").save(fn)
            patches.append(lit_quad(quad(C, u0, u1, H - y1, H - y0, 0.03), fn, plate))
        def copy(src, name):
            fn = os.path.join(IMG, name)
            Image.open(src).convert("RGB").save(fn)
            return fn
        scr = textured_quad(quad(C, C.AA_U0, C.AA_U0 + C.AA_W, C.AA_V0, C.AA_V1, -C.WIN_LAND + 0.06), copy(os.path.join(screens, "playing.png"), "_screen.png"))
        cardf = lit_quad(quad(C, C.CARD_U0, C.CARD_U0 + C.CARD_W, C.CARD_V0, C.CARD_V1, C.CARD_T + 0.06), copy(os.path.join(DEMO, "card_front.png"), "_card.png"), card)
        cardf.GetProperty().SetAmbient(0.38); cardf.GetProperty().SetDiffuse(0.55); cardf.GetProperty().SetSpecular(0.05)
        shell = [body, plate, rail]
        return shell, shell + [glass, scr] + patches, shell + [glass, card, scr, cardf] + patches

    f = (C.BODY_W / 2, C.BODY_D / 2 - 6, C.Z_TOP / 2 - 2)
    hero_cam = (f[0] + 170, f[1] - 430, f[2] + 255)
    n = (0, -C.SA, C.CA)
    c = C.to_device(C.PLATE_W / 2, C.PLATE_H / 2 - 4, 0)
    for finish in ("black", "white"):
        shell, empty, scene = scene_for(finish)
        tag = "" if finish == "black" else "_white"
        render(os.path.join(IMG, "hero%s.png" % tag), scene, hero_cam, f, size=(2000, 1500))
        render(os.path.join(IMG, "back%s.png" % tag), shell, (f[0] - 280, f[1] + 420, f[2] + 170), f, size=(1600, 1200))
        if finish == "white":
            render(os.path.join(IMG, "hero_white_no_card.png"), empty, hero_cam, f, size=(2000, 1500))
        if finish == "black":
            render(os.path.join(IMG, "hero_left.png"), scene, (f[0] - 250, f[1] - 400, f[2] + 190), f, size=(2000, 1500))
            render(os.path.join(IMG, "front.png"), scene, (c[0] + n[0] * 560, c[1] + n[1] * 560, c[2] + n[2] * 560), c, size=(2000, 1700), view_angle=17)
            render(os.path.join(IMG, "hero_no_card.png"), empty, hero_cam, f, size=(2000, 1500))
            render(os.path.join(IMG, "front_empty.png"), empty, (c[0] + n[0] * 560, c[1] + n[1] * 560, c[2] + n[2] * 560), c, size=(2000, 1700), view_angle=17)
    inside = [actor("face_plate", (0.30, 0.30, 0.29), ambient=0.5), actor("card_rail", (0.3, 0.3, 0.29), ambient=0.5), actor("board", (0.12, 0.25, 0.45), ambient=0.6), actor("pn532", (0.65, 0.12, 0.10), ambient=0.6), actor("brackets", (0.95, 0.45, 0.2), ambient=0.6)]
    render(os.path.join(IMG, "inside.png"), inside, (f[0] - 120, f[1] + 420, f[2] - 60), f, size=(1600, 1200), ssao=False)
