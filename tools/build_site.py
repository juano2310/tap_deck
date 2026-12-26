"""Adds the firmware and the USB install page to the built web app.

    python tools/build_site.py <release folder or ""> <site folder>

The site then has: / the app, /install/ the USB installer, /firmware/ the latest release. The
firmware has to be part of the site, because browsers cannot read GitHub's release downloads.
"""
import hashlib
import json
import pathlib
import shutil
import sys

root = pathlib.Path(__file__).resolve().parent.parent
release = pathlib.Path(sys.argv[1]) if sys.argv[1] else None
site = pathlib.Path(sys.argv[2])

install = site / "install"
shutil.copytree(root / "site" / "install", install, dirs_exist_ok=True)
for font in ("Inter-Regular.otf", "Inter-Medium.otf", "JetBrainsMono-Medium.ttf"):
    shutil.copyfile(root / "app" / "assets" / "fonts" / font, install / font)

if release is None or not (release / "manifest.json").exists():
    print("no release yet: the site has no firmware")
    sys.exit(0)

firmware = site / "firmware"
firmware.mkdir(parents=True, exist_ok=True)
info = json.loads((release / "manifest.json").read_text())
for board, b in info["boards"].items():
    for kind in ("app", "full"):
        data = (release / b[kind]["file"]).read_bytes()
        if len(data) != b[kind]["size"] or hashlib.sha256(data).hexdigest() != b[kind]["sha256"]:
            sys.exit(f"{b[kind]['file']} does not match the manifest")
        (firmware / b[kind]["file"]).write_bytes(data)
    # For ESP Web Tools: the full image in parts, leaving out 0x9000 to 0xe000 where the settings are,
    # so installing over an older version keeps them unless the user asks to erase.
    start = 0x1000 if b["chip"] == "ESP32" else 0
    parts = []
    for name, begin, end in (("boot", start, 0x8000), ("partitions", 0x8000, 0x9000), ("slot", 0xE000, 0x10000), ("app", 0x10000, len(data))):
        file = f"tapdeck-{board}-{name}.part.bin"
        (install / file).write_bytes(data[begin:end])
        parts.append({"path": file, "offset": begin})
    (install / f"{board}.json").write_text(json.dumps({
        "name": "Tap Deck",
        "version": info["version"],
        "new_install_prompt_erase": True,
        "builds": [{"chipFamily": b["chip"], "parts": parts}],
    }, indent=2))
shutil.copyfile(release / "manifest.json", firmware / "manifest.json")
print("firmware", info["version"], "added")
