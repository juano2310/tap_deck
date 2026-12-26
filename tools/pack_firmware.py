"""Turns one board's Arduino build into the files a release holds.

    python tools/pack_firmware.py <board> <version> <build folder> <output folder>

Writes tapdeck-<board>-app.bin (what the app and the web page send to a device),
tapdeck-<board>-full.bin (everything, to flash over USB at address 0) and <board>.json, their
sizes and checksums. With --manifest <version> <folder> it joins the .json files to manifest.json.
"""
import hashlib
import json
import pathlib
import sys

CHIPS = {"2.8": "ESP32", "3.5-lcdwiki": "ESP32-S3", "3.5-waveshare": "ESP32-S3"}
APP_AT = 0x10000


def entry(path):
    data = path.read_bytes()
    return {"file": path.name, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}


def pack(board, version, build, out):
    app = (build / "tapdeck.ino.bin").read_bytes()
    full = (build / "tapdeck.ino.merged.bin").read_bytes()
    if f"TAPDECK-BOARD={board};".encode() not in app:
        sys.exit(f"this build is not for the {board} board")
    if version.encode() not in app:
        sys.exit(f"this build does not say it is version {version}")
    if full[APP_AT:APP_AT + len(app)] != app:
        sys.exit("the full image does not hold this firmware")
    out.mkdir(parents=True, exist_ok=True)
    (out / f"tapdeck-{board}-app.bin").write_bytes(app)
    (out / f"tapdeck-{board}-full.bin").write_bytes(full[:APP_AT + len(app)])       # without the empty rest of the flash
    info = {
        "chip": CHIPS[board],
        "app": entry(out / f"tapdeck-{board}-app.bin"),
        "full": entry(out / f"tapdeck-{board}-full.bin"),
    }
    (out / f"{board}.json").write_text(json.dumps(info, indent=2) + "\n")
    print(board, version, len(app), "bytes")


def manifest(version, folder):
    boards = {}
    for board in CHIPS:
        part = folder / f"{board}.json"
        boards[board] = json.loads(part.read_text())
        part.unlink()
    (folder / "manifest.json").write_text(json.dumps({"version": version, "boards": boards}, indent=2) + "\n")
    names = sorted(p for p in folder.iterdir() if p.name != "SHA256SUMS.txt")
    (folder / "SHA256SUMS.txt").write_text("".join(f"{hashlib.sha256(p.read_bytes()).hexdigest()}  {p.name}\n" for p in names))


if sys.argv[1:2] == ["--manifest"] and len(sys.argv) == 4:
    manifest(sys.argv[2], pathlib.Path(sys.argv[3]))
elif len(sys.argv) == 5:
    pack(sys.argv[1], sys.argv[2], pathlib.Path(sys.argv[3]), pathlib.Path(sys.argv[4]))
else:
    sys.exit(__doc__)
