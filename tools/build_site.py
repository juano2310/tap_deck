"""Puts the web site together.

    python3 tools/build_site.py -o _site [--site-url https://juano2310.github.io/tap_deck/] [--repo juano2310/tap_deck]
                                [--app app/build/web] [--release release] [--releases releases.json]

The result:
  /            the web site, from site/
  /app/        the app as a web page (the Flutter web build). Without one, a page that says it is missing
  /install/    the USB installer: the page writes the latest firmware with esptool-js, which is fetched from
               npm when the site is built (one pinned version, checked against its hash) and served from
               the site itself
  /firmware/   the latest release. The apps and the devices look for updates here, so this address must not move

The albums the page shows are listed in site/albums.json. For each, this looks the album up in Apple's
public catalogue (the lookup the app uses) and writes into the page the songs, their lengths and the address
of the cover. Only the address: the picture stays on Apple's servers and the visitor's browser fetches it
there. Where the lookup fails, the album keeps what albums.json says and is shown without a cover.
--no-lookup skips it.

The firmware has to be part of the site, because browsers cannot read GitHub's release downloads.
"""
import argparse
import base64
import hashlib
import html
import io
import json
import pathlib
import re
import shutil
import sys
import tarfile
import tempfile
import urllib.request
from urllib.parse import urlencode, urlparse

root = pathlib.Path(__file__).resolve().parent.parent
ap = argparse.ArgumentParser()
ap.add_argument("-o", "--out", required=True)
ap.add_argument("--site-url", default="https://juano2310.github.io/tap_deck/")
ap.add_argument("--repo", default="juano2310/tap_deck")
ap.add_argument("--app", default="")
ap.add_argument("--release", default="")
ap.add_argument("--releases", default="")
ap.add_argument("--no-lookup", action="store_true")
args = ap.parse_args()

out = pathlib.Path(args.out)
site_url = args.site_url.rstrip("/") + "/"
base = urlparse(site_url).path or "/"
repo_url = "https://github.com/" + args.repo

# ---- the site itself
if out.exists():
    shutil.rmtree(out)
shutil.copytree(root / "site", out, ignore=shutil.ignore_patterns("src", "app-missing.html"))
(out / ".nojekyll").write_text("")


# ---- the albums on the page, with what Apple's catalogue says about them
def apple(path, **query):
    with urllib.request.urlopen("https://itunes.apple.com/" + path + "?" + urlencode(query), timeout=8) as r:
        return json.load(r)["results"]


def looked_up(album):
    plain = lambda t: re.sub(r"\W+", "", t).lower()
    if album.get("apple"):
        found = apple("lookup", id=album["apple"], entity="song", limit=200, country="US")
    else:
        hits = [r for r in apple("search", term=album["artist"] + " " + album["title"], entity="album", limit=25, country="US")
                if plain(r.get("artistName", "")) == plain(album["artist"]) and plain(r.get("collectionName", "")).startswith(plain(album["title"]))]
        exact = [r for r in hits if plain(r["collectionName"]) == plain(album["title"])]
        pick = (exact or sorted(hits, key=lambda r: r.get("trackCount", 999)))[0]         # the plain edition before the long ones
        found = apple("lookup", id=pick["collectionId"], entity="song", limit=200, country="US")
    about = next(r for r in found if r.get("wrapperType") == "collection")
    songs = sorted((r for r in found if r.get("wrapperType") == "track" and r.get("kind") == "song"),
                   key=lambda r: (r.get("discNumber", 1), r.get("trackNumber", 0)))
    if not songs or "100x100bb" not in about.get("artworkUrl100", ""):
        raise ValueError("nothing usable came back")
    return dict(album, cover=about["artworkUrl100"].replace("100x100bb", "{size}x{size}bb"), url=about.get("collectionViewUrl", "").split("?")[0],
                tracks=[[r["trackName"], round(r.get("trackTimeMillis", 0) / 1000)] for r in songs])


albums = json.loads((root / "site" / "albums.json").read_text())
if not args.no_lookup:
    for i, album in enumerate(albums):
        try:
            albums[i] = looked_up(album)
            print("album: %s, %d songs" % (album["title"], len(albums[i]["tracks"])))
        except Exception as error:                              # the page still works: this album has no cover
            print("::warning::%s could not be looked up (%s): shown without its cover." % (album["title"], error))
inline = lambda value: json.dumps(value, ensure_ascii=False, separators=(",", ":")).replace("</", "<\\/")
shots = json.loads((root / "site" / "shots.json").read_text())
for name in ("albums.json", "shots.json"):                      # both are written into the page
    (out / name).unlink()


# ---- firmware: the latest release for the apps and devices, and in parts for the USB installer
BOARDS = {"3.5-waveshare": ("Waveshare 3.5 inch", "ESP32-S3-Touch-LCD-3.5"),       # the installer lists them in this order
          "3.5-lcdwiki": ("LCDwiki 3.5 inch", "ES3C35P")}
# The flashing library. One version, checked against the hash the npm registry gives for it.
ESPTOOL_JS = {"version": "0.6.1",
              "integrity": "sha512-WNgQTfaEIgHyEiT56pI5v7Tq6Pzjc2XaibLxAtWY4v3zE2Ofk5ImkJY5foEUr0JrdkfHWf6rNizAewN4/kSpHw=="}


def vendor_esptool():
    """Puts esptool-js's single-file bundle on the site and returns its path from the site's root."""
    v = ESPTOOL_JS["version"]
    algo, want = ESPTOOL_JS["integrity"].split("-", 1)
    good = lambda data: base64.b64encode(hashlib.new(algo, data).digest()).decode() == want
    kept = pathlib.Path(tempfile.gettempdir()) / "tapdeck-site" / f"esptool-js-{v}.tgz"
    data = kept.read_bytes() if kept.is_file() else b""
    if not good(data):
        with urllib.request.urlopen(f"https://registry.npmjs.org/esptool-js/-/esptool-js-{v}.tgz", timeout=30) as r:
            data = r.read()
        if not good(data):
            raise ValueError("the download does not match the pinned hash")
        kept.parent.mkdir(parents=True, exist_ok=True)
        kept.write_bytes(data)
    folder = out / "vendor" / f"esptool-js-{v}"
    folder.mkdir(parents=True, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(data), mode="r:gz") as t:
        for name, dest in (("package/bundle.js", "bundle.js"), ("package/LICENSE", "LICENSE")):
            (folder / dest).write_bytes(t.extractfile(name).read())
    return f"vendor/esptool-js-{v}/bundle.js"


installer = {"available": False, "boards": []}
release = pathlib.Path(args.release) if args.release else None
if release is None or not (release / "manifest.json").exists():
    print("::warning::No release yet: the site has no firmware.")
else:
    firmware, install = out / "firmware", out / "install"
    firmware.mkdir(parents=True, exist_ok=True)
    info = json.loads((release / "manifest.json").read_text())
    info["boards"] = {board: info["boards"][board] for board in BOARDS if board in info["boards"]}       # releases up to January 2027 also hold a 2.8 inch one
    for board, b in info["boards"].items():
        for kind in ("app", "full"):
            data = (release / b[kind]["file"]).read_bytes()
            if len(data) != b[kind]["size"] or hashlib.sha256(data).hexdigest() != b[kind]["sha256"]:
                sys.exit(f"{b[kind]['file']} does not match the manifest")
            (firmware / b[kind]["file"]).write_bytes(data)
        # The full image in parts, leaving out 0x9000 to 0xe000 where the settings are, so installing over
        # an older version keeps them unless the user asks to erase everything first.
        parts = []
        for name, title, begin, end in (("boot", "Bootloader", 0, 0x8000), ("partitions", "Partition table", 0x8000, 0x9000),
                                        ("slot", "Start slot", 0xE000, 0x10000), ("app", "Firmware", 0x10000, len(data))):
            file = f"tapdeck-{board}-{name}.part.bin"
            piece = data[begin:end]
            (install / file).write_bytes(piece)
            parts.append({"path": file, "offset": begin, "size": len(piece), "sha256": hashlib.sha256(piece).hexdigest(), "title": title})
        name, detail = BOARDS[board]
        installer["boards"].append({"id": board, "name": name, "detail": detail, "chip": b["chip"], "flashEnd": len(data), "parts": parts})
    (firmware / "manifest.json").write_text(json.dumps(info, indent=2) + "\n")
    installer.update(available=True, version=info["version"])
    try:
        installer["esptool"] = base + vendor_esptool()
    except Exception as error:                                  # the page then says that it cannot install
        installer["available"] = False
        print("::warning::esptool-js could not be fetched (%s): the USB installer is switched off." % error)
    print("firmware", info["version"], "added")

# the mark that stands before the name, taken from the logo's own file so the two cannot drift apart
logo = (root / "assets" / "logo" / "tapdeck_mark_small.svg").read_text()
mark = ('<svg class="mark" viewBox="%s" aria-hidden="true" focusable="false"><path fill="currentColor" fill-rule="evenodd" d="%s"/></svg>'
        % (re.search(r'viewBox="([^"]+)"', logo).group(1), re.search(r' d="([^"]+)"', logo).group(1)))


def fill(text):
    return (text.replace("%SITE_URL%", site_url).replace("%BASE%", base).replace("%REPO_URL%", repo_url).replace("%MARK%", mark)
            .replace("%ALBUMS%", inline(albums)).replace("%SHOTS%", inline(shots)).replace("%INSTALLER%", inline(installer)))


# the stylesheet goes out without its comments and line breaks (the readable one stays in site/)
css = out / "site.css"
text = re.sub(r"/\*.*?\*/", "", css.read_text(), flags=re.S)
text = re.sub(r"\s+", " ", text)
text = re.sub(r" ?([{};]) ?", r"\1", text).replace(";}", "}")
css.write_text(text.strip() + "\n")

# ---- the app
app = pathlib.Path(args.app) if args.app else None
if app and (app / "index.html").exists() and (app / "main.dart.js").exists():
    shutil.copytree(app, out / "app")
    print("app: added")
else:
    (out / "app").mkdir()
    (out / "app" / "index.html").write_text(fill((root / "site" / "app-missing.html").read_text()))
    print("::warning::The app was not built, so /app/ only says that it is missing.")

# ---- releases, newest first, as rows on the start page
rows = []
if args.releases and pathlib.Path(args.releases).exists():
    for r in json.loads(pathlib.Path(args.releases).read_text() or "[]")[:5]:
        tag = r.get("tagName", "")
        if not tag or r.get("isDraft") or r.get("isPrerelease"):
            continue
        rows.append('      <a class="fox-news__row" href="%s/releases/tag/%s"><span class="fox-news__date">%s</span>'
                    '<span class="fox-news__title">Version %s.</span><span class="fox-news__more">Notes &rarr;</span></a>'
                    % (repo_url, html.escape(tag), html.escape((r.get("publishedAt") or "")[:10]), html.escape(tag.lstrip("v"))))
for page in out.rglob("*.html"):
    if out / "app" in page.parents:
        continue                                             # the app's own pages: leave them alone
    text = page.read_text()
    if rows and "<!-- releases:start -->" in text:
        a, b = text.index("<!-- releases:start -->"), text.index("<!-- releases:end -->")
        text = text[:a] + "<!-- releases:start -->\n" + "\n".join(rows) + "\n" + text[b:]
    page.write_text(fill(text))
print("releases listed:", len(rows))

