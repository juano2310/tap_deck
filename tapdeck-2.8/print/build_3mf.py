"""Bambu Studio project files (.3mf) for the Bambu Lab H2D, one per plate.

Bambu Studio's own command line loads the printed parts and writes each project, so the files
have exactly the structure Bambu Studio expects. The printer, process and filament are Bambu's
stock H2D presets; the few values changed for these parts are recorded as changes to the stock
process, which is how Bambu Studio itself saves a tweaked project.

    python3 build_3mf.py            # writes ../case/out/3mf/*.3mf and checks each by slicing it

Needs an unpacked Bambu Studio for Linux (set BAMBU_STUDIO_DIR to its folder).
"""
import json, math, os, re, shutil, subprocess, sys, tempfile, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from presets import Presets, META

STL = os.path.join(HERE, "..", "case", "out")
OUT = os.path.join(STL, "3mf")
BS_DIR = os.environ.get("BAMBU_STUDIO_DIR", os.path.expanduser("~/tools/bambu/squashfs-root"))
BS = os.path.join(BS_DIR, "AppRun")
PROFILES = os.path.join(BS_DIR, "resources", "profiles", "BBL")

PRINTER = "Bambu Lab H2D 0.4 nozzle"
FILAMENT = "Bambu PLA Matte @BBL H2D"
BED = "Textured PEI Plate"
COLOUR = "#000000"
# what the H2D has fitted, for the check slice only: one standard nozzle on each side
NOZZLES = ["--extruder-nozzle-count", "1,1", "--extruder-nozzle-volume-type", "Standard,Standard"]

STRONG = {"wall_loops": "4"}        # screw posts and bosses print solid, which is what the M3 screws bite into
JOBS = [
    dict(file="tapdeck-body.3mf", plate="Body", process="0.16mm Standard @BBL H2D",
         parts=[("body.stl", "Body", 1)],
         # finer layers for the rounded top and corners; seam at the back
         changes=dict(STRONG, seam_position="back")),
    dict(file="tapdeck-face-plate-ledge.3mf", plate="Face plate, card ledge", process="0.20mm Standard @BBL H2D",
         parts=[("face_plate.stl", "Face plate", 1), ("card_rail.stl", "Card ledge", 1)],
         # 7 + 8 solid layers of 0.2 mm make the 3 mm plate solid right through
         changes=dict(STRONG, bottom_shell_layers="7", top_shell_layers="8")),
    dict(file="tapdeck-body-volume-knob.3mf", plate="Body with volume knob", process="0.16mm Standard @BBL H2D",
         parts=[("body_volume_knob.stl", "Body with volume knob", 1)],
         changes=dict(STRONG, seam_position="back")),
    dict(file="tapdeck-volume-knobs.3mf", plate="Knobs for a 15 and a 20 mm shaft", process="0.16mm Standard @BBL H2D",
         parts=[("volume_knob_15.stl", "Knob, 15 mm shaft", 1), ("volume_knob_20.stl", "Knob, 20 mm shaft", 1)],
         changes=dict(STRONG)),
    dict(file="tapdeck-body-volume-knob-modulino.3mf", plate="Body with volume knob, Modulino", process="0.16mm Standard @BBL H2D",
         parts=[("body_volume_knob_modulino.stl", "Body with volume knob, Modulino", 1)],
         changes=dict(STRONG, seam_position="back")),
    dict(file="tapdeck-volume-knob-modulino.3mf", plate="Knob, Modulino", process="0.16mm Standard @BBL H2D",
         parts=[("volume_knob_modulino.stl", "Knob, Modulino", 1)],
         changes=dict(STRONG)),
    dict(file="tapdeck-uv-rig.3mf", plate="UV printing prop", process="0.20mm Standard @BBL H2D",
         parts=[("uv_rig.stl", "UV printing prop", 1)],
         changes=dict()),
    dict(file="tapdeck-usb-socket-test.3mf", plate="USB socket test piece", process="0.16mm Standard @BBL H2D",
         parts=[("usb_socket_test.stl", "USB socket test piece", 1)],
         changes=dict(STRONG, seam_position="back")),      # same as the body, so the fit is the same
]


def studio(args, cwd):
    r = subprocess.run([BS] + args, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=3000)
    open(os.path.join(cwd, "log.txt"), "a").write(r.stdout)
    res = os.path.join(cwd, "result.json")
    out = json.load(open(res)) if os.path.exists(res) else {"return_code": r.returncode, "error_string": r.stdout[-400:]}
    if os.path.exists(res):
        os.remove(res)
    return out


def builtin_defaults(work):
    """Bambu Studio's built-in default for every setting: what it writes when a preset says nothing."""
    d = os.path.join(work, "defaults")
    os.makedirs(d)
    for kind, body in (("machine", {"printer_model": "Bambu Lab H2D", "printer_variant": "0.4"}),
                       ("process", {"compatible_printers": ["blank"]}), ("filament", {"compatible_printers": ["blank"]})):
        json.dump(dict({"type": kind, "name": "blank", "from": "system"}, **body), open(os.path.join(d, kind + ".json"), "w"))
    shutil.copy(os.path.join(STL, "face_plate.stl"), d)
    res = studio(["--debug", "1", "--load-settings", "machine.json;process.json", "--load-filaments", "filament.json", "--export-3mf", os.path.join(d, "d.3mf"), "face_plate.stl"], d)
    assert res.get("return_code") == 0, res
    return json.loads(zipfile.ZipFile(os.path.join(d, "d.3mf")).read("Metadata/project_settings.config"))


def rewrite(src, dest, edits):
    """copy a 3mf, replacing the named members"""
    with zipfile.ZipFile(src) as zin, zipfile.ZipFile(dest, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zout:
        for item in zin.infolist():
            data = zin.read(item.filename)
            if item.filename in edits:
                data = edits[item.filename](data.decode("utf-8")).encode("utf-8")
            zout.writestr(item, data, zipfile.ZIP_DEFLATED)


def build(job, presets, work):
    d = os.path.join(work, job["file"][:-4])
    os.makedirs(d)
    machine, filament = presets.full("machine", PRINTER), presets.full("filament", FILAMENT)
    process = presets.full("process", job["process"])
    for k, v in job["changes"].items():
        assert isinstance(process.get(k), str), k
        process[k] = v
    process["different_settings_to_system"] = [";".join(sorted(job["changes"])), "", ""]
    for name, cfg in (("machine", machine), ("process", process), ("filament", filament)):
        json.dump(cfg, open(os.path.join(d, name + ".json"), "w"), indent=1)
    stls = []
    for fn, _, _ in job["parts"]:
        shutil.copy(os.path.join(STL, fn), os.path.join(d, fn))
        stls.append(fn)
    base = os.path.join(d, "base.3mf")
    res = studio(["--debug", "2", "--orient", "0", "--arrange", "1", "--load-settings", "machine.json;process.json", "--load-filaments", "filament.json",
                  "--curr-bed-type", BED, "--filament-colour", COLOUR, "--clone-objects", ",".join(str(n) for _, _, n in job["parts"]),
                  "--export-3mf", base] + stls, d)
    assert res.get("return_code") == 0 and os.path.exists(base), res

    def model_settings(text):
        for fn, nice, _ in job["parts"]:
            text = text.replace('<metadata key="name" value="%s"/>' % fn, '<metadata key="name" value="%s"/>' % nice)
            text = re.sub(r'<metadata key="name" value="%s_(\d+)"/>' % re.escape(fn), lambda m: '<metadata key="name" value="%s %s"/>' % (nice, m.group(1)), text)
        return text.replace('<metadata key="plater_name" value=""/>', '<metadata key="plater_name" value="%s"/>' % job["plate"])

    def model(text):
        return text.replace('<metadata name="Title"></metadata>', '<metadata name="Title">Tap Deck: %s</metadata>' % job["plate"])

    dest = os.path.join(OUT, job["file"])
    rewrite(base, dest, {"Metadata/model_settings.config": model_settings, "3D/3dmodel.model": model})
    return dest, dict(machine=machine, process=process, filament=filament)


def same(a, b):
    if a == b or str(a) == str(b):
        return True
    if isinstance(a, list) and len(a) == 1 and not isinstance(b, list):       # a one-item list against a single value
        return same(a[0], b)
    if isinstance(b, list) and len(b) == 1 and not isinstance(a, list):
        return same(a, b[0])
    if isinstance(a, str) and isinstance(b, str) and a.replace("x", ",") == b.replace("x", ","):   # points: 0.3x0.5 or 0.3,0.5
        return True
    try:
        if isinstance(a, list) and isinstance(b, list) and len(a) == len(b):
            return all(x == y or float(str(x).rstrip("%")) == float(str(y).rstrip("%")) for x, y in zip(a, b))
        return float(str(a).rstrip("%")) == float(str(b).rstrip("%"))
    except (ValueError, TypeError):
        return False


MAX_OVER_NOTHING = 14.0     # mm: the longest a single printed line may run with no plastic under it (a bridge)
LEAN = 1.0                  # mm: a line this close to a line of the layer below counts as held. That is two line
                            # widths, which is how far the rounded top of a hole steps in on one layer


def over_nothing(gcode, limit=MAX_OVER_NOTHING):
    """Lines in the sliced G-code that run further than `limit` with nothing printed under them.

    The slicer does not warn about these: a wall that starts in mid-air is still called a wall. So this
    takes every printed line of every layer and measures how much of it has no line of the layer below
    under it or within LEAN of it. Returns (height, length, kind of line) for the worst line of each layer that has one."""
    from shapely.geometry import LineString
    from shapely.ops import unary_union
    layers, z, x, y, feat = {}, None, None, None, ""
    for line in gcode.splitlines():
        if line.startswith("; Z_HEIGHT:"):
            z = round(float(line.split(":")[1]), 2)
            layers.setdefault(z, [])
        elif line.startswith("; FEATURE:"):
            feat = line.split(":", 1)[1].strip()
        elif line.startswith(("G1 ", "G0 ", "G2 ", "G3 ")):
            m = dict((k, float(v)) for k, v in re.findall(r"([XYE])(-?\d*\.?\d+)", line.split(";")[0]))
            nx, ny = m.get("X", x), m.get("Y", y)
            if z is not None and x is not None and ("X" in m or "Y" in m) and m.get("E", 0) > 0 and (nx, ny) != (x, y):
                layers[z].append(((x, y), (nx, ny), feat))
            x, y = nx, ny
    zs = sorted(layers)
    found = []
    for a, b in zip(zs, zs[1:]):
        long_lines = [l for l in layers[b] if math.hypot(l[1][0] - l[0][0], l[1][1] - l[0][1]) >= limit]
        if not long_lines or not layers[a]:
            continue
        below = unary_union([LineString([p, q]).buffer(LEAN) for p, q, _ in layers[a]])
        worst = (0, "")
        for p, q, f in long_lines:
            free = LineString([p, q]).difference(below)
            n = max((g.length for g in getattr(free, "geoms", [free])), default=0) if not free.is_empty else 0
            worst = max(worst, (n, f))
        if worst[0] >= limit:
            found.append((b, round(worst[0], 1), worst[1]))
    return found


def check(job, path, full, work, defaults):
    """Open the finished file in Bambu Studio again, compare its settings with the presets, and slice it."""
    info = {}
    with zipfile.ZipFile(path) as z:
        cfg = json.loads(z.read("Metadata/project_settings.config"))
        ms = z.read("Metadata/model_settings.config").decode()
    # every value of the three resolved presets must have arrived in the project unchanged
    skip = set(META) | {"filament_id", "compatible_printers", "different_settings_to_system", "upward_compatible_machine", "compatible_prints",
                         "printer_settings_id", "print_settings_id", "filament_settings_id", "default_print_profile", "default_filament_profile",
                         "filament_colour", "default_filament_colour"}
    wrong, unknown, compared = [], set(), 0
    for kind in ("machine", "process", "filament"):
        for k, v in full[kind].items():
            if k in skip:
                continue
            if k not in defaults and k not in cfg:
                unknown.add(k)            # the preset file carries a key this Bambu Studio has no setting for; it drops it
                continue
            if k.startswith("filament_dev_"):
                continue                  # drying hints for the AMS, not used for slicing; the command line keeps one value of each
            if kind == "process" and k in full["filament"]:
                continue                  # a filament setting left in a process file: the filament's value is the one used
            compared += 1
            if not same(cfg.get(k), v):
                wrong.append("%s.%s: preset %s, file %s" % (kind, k, str(v)[:40], str(cfg.get(k))[:40]))
    info["unknown"] = sorted(unknown)
    info.update(preset_values=compared, wrong=wrong,
                printer=cfg["printer_settings_id"], process=cfg["print_settings_id"], filament=cfg["filament_settings_id"][0], bed=cfg["curr_bed_type"],
                changed=cfg["different_settings_to_system"], names=re.findall(r'<object id="\d+">\s*<metadata key="name" value="([^"]*)"', ms),
                plate=re.search(r'key="plater_name" value="([^"]*)"', ms).group(1))
    d = os.path.join(work, "check-" + job["file"][:-4])
    os.makedirs(d)
    sliced = os.path.join(d, "sliced.3mf")
    res = studio(["--debug", "2"] + NOZZLES + ["--slice", "0", "--export-3mf", sliced, path], d)
    info["ok"] = res.get("return_code") == 0 and os.path.exists(sliced)
    info["error"] = None if info["ok"] else res.get("error_string")
    if not info["ok"]:
        return info
    with zipfile.ZipFile(sliced) as z:
        si = z.read("Metadata/slice_info.config").decode()
        g = z.read("Metadata/plate_1.gcode").decode("utf-8", "replace")
    def meta(key):
        m = re.search(r'key="%s" value="([^"]*)"' % key, si)
        return m.group(1) if m else None
    def gc(key):
        m = re.search(r"^; %s = (.*)$" % key, g, re.M)
        return m.group(1).strip() if m else None
    info.update(seconds=int(meta("prediction")), grams=float(meta("weight")), support_used=meta("support_used"), outside=meta("outside"), nozzle=meta("filament_maps"),
                objects=len(re.findall(r"<object ", si)), warnings=re.findall(r'<warning[^>]*msg="([^"]*)"', si),
                layers=int(re.search(r"; total layer number: (\d+)", g).group(1)),
                gcode=dict(printer_model=gc("printer_model"), layer_height=gc("layer_height"), curr_bed_type=gc("curr_bed_type"), enable_support=gc("enable_support"),
                           printable_height=gc("printable_height"), **{k: gc(k) for k in job["changes"]}),
                h2d_start="===== machine: H2D" in g, over_nothing=over_nothing(g))
    return info


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    work = tempfile.mkdtemp(prefix="tapdeck3mf")
    defaults = builtin_defaults(work)
    presets = Presets(PROFILES, defaults)
    bad = 0
    done = os.path.join(OUT, "check.json")
    report = json.load(open(done)) if len(sys.argv) > 1 and os.path.exists(done) else {}
    for job in [j for j in JOBS if len(sys.argv) < 2 or j["file"] in sys.argv[1:]]:      # name files to build only those
        path, full = build(job, presets, work)
        info = check(job, path, full, work, defaults)
        g = info.get("gcode", {})
        good = (info["ok"] and not info["wrong"] and info["printer"] == PRINTER and info["process"] == job["process"] and info["filament"] == FILAMENT
                and info["bed"] == BED and info["changed"][0] == ";".join(sorted(job["changes"])) and info["support_used"] == "false" and info["outside"] == "false"
                and info["objects"] == sum(n for _, _, n in job["parts"]) and info["h2d_start"] and g.get("printer_model") == "Bambu Lab H2D"
                and all(g.get(k) == v for k, v in job["changes"].items()) and not info["warnings"] and not info["over_nothing"])
        bad += not good
        t = info.get("seconds") or 0
        print("%-40s %s" % (job["file"], "ok" if good else "PROBLEM"))
        print("    %s | %s | %s | %s" % (info["printer"], info["process"], info["filament"], info["bed"]))
        print("    changed from stock: %s" % ", ".join("%s = %s" % kv for kv in sorted(job["changes"].items())))
        print("    %d preset values compared with the file, %d differ" % (info["preset_values"], len(info["wrong"])))
        for w in info["wrong"][:30]:
            print("        " + w)
        print("    %d keys in the preset files are not settings in this Bambu Studio and were dropped by it: %s" % (len(info["unknown"]), ", ".join(info["unknown"])))
        if info["ok"]:
            print("    sliced: %d object(s), %d layers, %dh %02dm, %.0f g, supports %s, nozzle %s, H2D start code %s" %
                  (info["objects"], info["layers"], t // 3600, t % 3600 // 60, info["grams"], info["support_used"], info["nozzle"], info["h2d_start"]))
            print("    objects: %s | plate: %s" % (", ".join(sorted(set(info["names"]))), info["plate"]))
            if info["over_nothing"]:
                for z, n, f in info["over_nothing"]:
                    print("    PRINT PROBLEM at %.1f mm up: a line of %s runs %.0f mm with nothing under it" % (z, f.lower(), n))
            else:
                print("    toolpaths: no printed line runs %.0f mm or more with nothing under it" % MAX_OVER_NOTHING)
        for w in info.get("warnings", []):
            print("    warning: " + w)
        if info.get("error"):
            print("    error: " + info["error"])
        report[job["file"]] = dict(seconds=info.get("seconds"), grams=info.get("grams"), layers=info.get("layers"), ok=good)
    json.dump(report, open(os.path.join(OUT, "check.json"), "w"), indent=1)
    print("work folder", work)
    sys.exit(1 if bad else 0)
