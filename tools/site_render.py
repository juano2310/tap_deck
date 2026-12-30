"""Pictures of the case for the web site, rendered from the case models with VTK (physically based shading).

    python3 tools/site_render.py <what> ...      # see the bottom of this file; tools/site_images.py runs it all

Run each version's case.py and artwork.py first: this reads their meshes (case/out/placed) and face artwork.
"""
import importlib.util, os, sys
import numpy as np
import vtk
from vtk.util import numpy_support as ns
from PIL import Image

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
PAGE = (10 / 255, 10 / 255, 9 / 255)             # fox-bg: pictures on the dark ground melt into the page
PAPER = (242 / 255, 241 / 255, 236 / 255)         # fox-text: the ground of a light band


def case_module(version):
    """the version's case.py, loaded under its own name so three versions can be open at once"""
    path = os.path.join(ROOT, "tapdeck-" + version, "case")
    sys.path.insert(0, path)
    try:
        spec = importlib.util.spec_from_file_location("case_" + version.replace(".", "_").replace("-", "_"), os.path.join(path, "case.py"))
        mod = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(mod)
    finally:
        sys.path.remove(path)
    return mod, path


def studio(boxes, floor=0.012, w=1024, h=512):
    """a dark room with a few soft boxes, as an image that wraps round the scene (z up)"""
    u = (np.arange(w) + 0.5) / w * 2 * np.pi
    v = (np.arange(h) + 0.5) / h * np.pi
    U, V = np.meshgrid(u, v)
    d = np.stack([np.sin(V) * np.cos(U), np.sin(V) * np.sin(U), np.cos(V)], -1)
    img = np.full((h, w), floor, np.float32)
    for direction, size, power in boxes:
        n = np.array(direction, float)
        n /= np.linalg.norm(n)
        ang = np.arccos((d @ n).clip(-1, 1))
        img += power * np.clip((size - ang) / (size * 0.45), 0, 1)
    e = np.repeat(img[..., None], 3, -1)
    im = vtk.vtkImageData()
    im.SetDimensions(w, h, 1)
    arr = ns.numpy_to_vtk(e[::-1].reshape(-1, 3).copy(), deep=True, array_type=vtk.VTK_FLOAT)
    arr.SetNumberOfComponents(3)
    im.GetPointData().SetScalars(arr)
    t = vtk.vtkTexture()
    t.SetInputData(im); t.SetColorModeToDirectScalars(); t.MipmapOn(); t.InterpolateOn()
    return t


def mesh(folder, name, rgb, rough=0.62):
    r = vtk.vtkSTLReader(); r.SetFileName(os.path.join(folder, name + ".stl")); r.Update()
    n = vtk.vtkPolyDataNormals(); n.SetInputConnection(r.GetOutputPort()); n.SetFeatureAngle(30); n.SplittingOn(); n.Update()
    m = vtk.vtkPolyDataMapper(); m.SetInputConnection(n.GetOutputPort())
    a = vtk.vtkActor(); a.SetMapper(m)
    p = a.GetProperty(); p.SetInterpolationToPBR(); p.SetColor(*rgb); p.SetRoughness(rough); p.SetMetallic(0.0)
    return a


def picture(corners, image, gain=1.0):
    """a flat picture that gives its own light (the screen, printed ink, a card): corners bottom left, bottom right, top right, top left"""
    pts = vtk.vtkPoints()
    for c in corners:
        pts.InsertNextPoint(*c)
    quad = vtk.vtkCellArray(); quad.InsertNextCell(4)
    for i in range(4):
        quad.InsertCellPoint(i)
    tc = vtk.vtkFloatArray(); tc.SetNumberOfComponents(2)
    for uv in ((0, 0), (1, 0), (1, 1), (0, 1)):
        tc.InsertNextTuple(uv)
    pd = vtk.vtkPolyData(); pd.SetPoints(pts); pd.SetPolys(quad); pd.GetPointData().SetTCoords(tc)
    im = image.convert("RGBA")
    a = np.asarray(im).astype(np.float32)
    a[..., :3] *= gain
    a = a.clip(0, 255).astype(np.uint8)[::-1]
    data = vtk.vtkImageData(); data.SetDimensions(im.width, im.height, 1)
    arr = ns.numpy_to_vtk(a.reshape(-1, 4).copy(), deep=True, array_type=vtk.VTK_UNSIGNED_CHAR); arr.SetNumberOfComponents(4)
    data.GetPointData().SetScalars(arr)
    tx = vtk.vtkTexture(); tx.SetInputData(data); tx.InterpolateOn(); tx.MipmapOn()
    m = vtk.vtkPolyDataMapper(); m.SetInputData(pd)
    act = vtk.vtkActor(); act.SetMapper(m); act.SetTexture(tx)
    p = act.GetProperty(); p.LightingOff()
    if a[..., 3].min() < 255:
        act.ForceTranslucentOn()
    return act


def knob_meshes():
    """the body with the hole for the knob, and the knob on its shaft, as meshes where they sit"""
    case = os.path.join(ROOT, "tapdeck-2.8", "case")
    if case not in sys.path:
        sys.path.append(case)
    import cadquery as cq
    import volume_knob as K
    folder = os.path.join(case, "out", "placed")
    parts = dict(body_volume_knob=K.make_body, volume_knob=lambda: K.placed_knob(K.make_knob(20.0)))
    for name, make in parts.items():
        path = os.path.join(folder, name + ".stl")
        if not os.path.exists(path) or os.path.getmtime(path) < os.path.getmtime(K.__file__):
            cq.exporters.export(make(), path, tolerance=0.02, angularTolerance=0.1)
    return folder


class Scene:
    def __init__(self, version="2.8", finish="black", knob=False):
        self.C, self.folder = case_module(version)
        self.finish = finish
        self.placed = os.path.join(self.folder, "out", "placed")
        C = self.C
        if finish == "black":
            body, plate = (0.030, 0.030, 0.029), (0.024, 0.024, 0.023)
        else:
            body, plate = (0.74, 0.735, 0.71), (0.78, 0.775, 0.75)
        self.shell = [mesh(self.placed, "body", body), mesh(self.placed, "face_plate", plate), mesh(self.placed, "card_rail", plate)]
        self.knob = None
        if knob:                                       # the body with the volume knob: one for all versions, made with the 2.8's files
            folder = knob_meshes()
            self.shell[0] = mesh(folder, "body_volume_knob", body)
            self.knob = mesh(folder, "volume_knob", (0.050, 0.050, 0.049) if finish == "black" else (0.70, 0.695, 0.67), rough=0.5)
            self.shell.append(self.knob)
        self.glass = mesh(self.placed, "glass", (0.003, 0.003, 0.004), rough=0.8)     # smoother, its edge round the picture glints in the lamp
        art = Image.open(os.path.join(self.folder, "out", "img", "face_art.png" if finish == "black" else "face_art_light.png")).convert("RGBA")
        H = C.PLATE_H
        self.art = picture(self.quad(0, C.PLATE_W, 0, H, 0.04), art, gain=0.92 if finish == "black" else 1.0)

    def turn_knob(self, degrees):
        """turns the knob clockwise, as seen by who turns it"""
        import volume_knob as K
        self.knob.SetOrigin(0, K.KNOB_Y, K.KNOB_Z)
        self.knob.SetOrientation(-degrees, 0, 0)

    def quad(self, u0, u1, v0, v1, w):
        C = self.C
        return [C.to_device(u0, v0, w), C.to_device(u1, v0, w), C.to_device(u1, v1, w), C.to_device(u0, v1, w)]

    def screen(self, image):
        C = self.C
        return picture(self.quad(C.AA_U0, C.AA_U0 + C.AA_W, C.AA_V0, C.AA_V1, -C.WIN_LAND + 0.06), image)

    def card(self, image, gain=0.9):
        C = self.C
        blank = mesh(self.placed, "card", (0.02, 0.02, 0.02))
        return [blank, picture(self.quad(C.CARD_U0, C.CARD_U0 + C.CARD_W, C.CARD_V0, C.CARD_V1, C.CARD_T + 0.06), image, gain)]

    def views(self):
        C = self.C
        f = (C.BODY_W / 2, C.BODY_D / 2 - 6, C.Z_TOP / 2 - 2)
        n = (0, -C.SA, C.CA)
        c = C.to_device(C.PLATE_W / 2, C.PLATE_H / 2 - 4, 0)
        return {
            "hero": dict(pos=(f[0] + 215, f[1] - 430, f[2] + 205), focal=f, angle=21),
            "left": dict(pos=(f[0] - 250, f[1] - 400, f[2] + 190), focal=f, angle=21),
            "front": dict(pos=tuple(c[i] + n[i] * 560 for i in range(3)), focal=c, angle=17, up=(0, C.CA, C.SA)),
            "back": dict(pos=(f[0] - 260, f[1] + 430, f[2] + 150), focal=f, angle=21),
        }

    def render(self, path, view, extra=(), size=(2400, 1500), shift=(0.0, 0.0), zoom=1.0, key=1.0, fill=1.0):
        dark = self.finish == "black"
        ren = vtk.vtkRenderer(); ren.SetBackground(*(PAGE if dark else PAPER))
        for a in list(self.shell) + [self.glass, self.art] + list(extra):
            ren.AddActor(a)
        v = self.views()[view] if isinstance(view, str) else view
        f = v["focal"]
        # soft boxes: a wide one above and in front, a strip behind on the left for the edges, a small one on the right
        boxes = [((-0.15, -0.5, 0.85), 0.55, 0.9 * fill), ((-0.85, 0.45, 0.3), 0.28, 2.6 * fill), ((0.9, 0.2, 0.4), 0.2, 1.2 * fill)]
        ren.UseImageBasedLightingOn()
        ren.SetEnvironmentTexture(studio(boxes, floor=0.012 if dark else 0.5), False)
        ren.SetEnvironmentUp(0, 0, 1); ren.SetEnvironmentRight(1, 0, 0)
        ren.AutomaticLightCreationOff()
        # a lamp close above the top left, so the light falls off across the face instead of lying flat on it
        lamp = vtk.vtkLight(); lamp.SetLightTypeToSceneLight(); lamp.SetPositional(True)
        lamp.SetPosition(f[0] - 150, f[1] - 210, f[2] + 330); lamp.SetFocalPoint(f[0] - 30, f[1], f[2] + 20)
        lamp.SetConeAngle(38); lamp.SetExponent(6); lamp.SetIntensity(key * (2.4 if dark else 1.2))
        lamp.SetAttenuationValues(0.2, 0.0, 0.000006)
        ren.AddLight(lamp)
        rw = vtk.vtkRenderWindow(); rw.SetOffScreenRendering(1); rw.SetSize(*size); rw.SetMultiSamples(8); rw.AddRenderer(ren)
        cam = ren.GetActiveCamera()
        cam.SetPosition(*v["pos"]); cam.SetFocalPoint(*f); cam.SetViewUp(*v.get("up", (0, 0, 1))); cam.SetViewAngle(v["angle"])
        cam.SetWindowCenter(*shift); cam.Zoom(zoom)
        ren.ResetCameraClippingRange()
        ren.SetUseDepthPeeling(1); ren.SetMaximumNumberOfPeels(4)
        basic = vtk.vtkRenderStepsPass()
        ao = vtk.vtkSSAOPass(); ao.SetRadius(16); ao.SetBias(0.5); ao.SetKernelSize(128); ao.BlurOn(); ao.SetDelegatePass(basic)
        ren.SetPass(ao)
        rw.Render()
        w2i = vtk.vtkWindowToImageFilter(); w2i.SetInput(rw); w2i.Update()
        os.makedirs(os.path.dirname(path), exist_ok=True)
        wr = vtk.vtkPNGWriter(); wr.SetFileName(path); wr.SetInputConnection(w2i.GetOutputPort()); wr.Write()
        self.last = (ren, size, rw)
        return path

    def where_point(self, point):
        """where a point in space landed in the last picture, as fractions of its width and height from the top left"""
        ren, size, _ = self.last
        co = vtk.vtkCoordinate(); co.SetCoordinateSystemToWorld(); co.SetValue(*[float(v) for v in point])
        x, y = co.GetComputedDoubleDisplayValue(ren)
        return x / size[0], 1 - y / size[1]

    def camera(self):
        """the last picture's camera: the unit vectors towards the viewer, to the viewer's right and up"""
        cam = self.last[0].GetActiveCamera()
        d = np.array(cam.GetDirectionOfProjection(), float)
        right = np.cross(d, np.array(cam.GetViewUp(), float)); right /= np.linalg.norm(right)
        return -d, right, np.cross(right, d)

    def where(self, u, v, w=0.0):
        """where a point of the face plate landed in the last picture, as fractions of its width and height from the top left"""
        ren, size, _ = self.last
        co = vtk.vtkCoordinate(); co.SetCoordinateSystemToWorld(); co.SetValue(*self.C.to_device(u, v, w))
        x, y = co.GetComputedDoubleDisplayValue(ren)
        return x / size[0], 1 - y / size[1]
