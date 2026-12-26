"""Checks that the firmware files the three versions share are still the same in each of them.

    python tools/check_shared.py          list the files that differ, fail if there are any
    python tools/check_shared.py --copy   copy them from tapdeck-2.8 to the other two

Only the files below may differ between versions: they hold what is special about a board or screen.
"""
import pathlib
import shutil
import sys

OWN = {"board.cpp", "board.h", "config.h", "fonts_data.cpp", "gfx.h", "nfc.cpp", "panel_init.h", "ui.cpp", "ui.h", "tapdeck.ino", "build_opt.h"}
root = pathlib.Path(__file__).resolve().parent.parent
first, *others = [root / f"tapdeck-{v}" / "firmware" / "tapdeck" for v in ("2.8", "3.5-lcdwiki", "3.5-waveshare")]

bad = 0
names = sorted({f.name for d in (first, *others) for f in d.iterdir() if f.is_file()} - OWN)
for name in names:
    for other in others:
        a, b = first / name, other / name
        if a.exists() and b.exists() and a.read_bytes().replace(b"\r\n", b"\n") == b.read_bytes().replace(b"\r\n", b"\n"):
            continue
        if "--copy" in sys.argv and a.exists():
            shutil.copyfile(a, b)
            print("copied", b.relative_to(root))
        else:
            print("differs:", b.relative_to(root))
            bad = 1
print(f"{len(names)} shared files checked")
sys.exit(bad)
