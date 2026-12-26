<h1>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo/tapdeck_mark_small.svg">
    <img src="assets/logo/tapdeck_mark_small_ink.svg" height="23" align="absmiddle" alt="">
  </picture>
  Tap Deck
</h1>

Tap an NFC card and the album starts on Sonos. Leave the card on the ledge while it plays. The
screen shows the cover, the song, the artist and the album, with Previous, Pause or Play, and Next.

| | [tapdeck-2.8](tapdeck-2.8) | [tapdeck-3.5-lcdwiki](tapdeck-3.5-lcdwiki) | [tapdeck-3.5-waveshare](tapdeck-3.5-waveshare) |
|---|---|---|---|
| | ![2.8](tapdeck-2.8/docs/img/front.png) | ![LCDwiki](tapdeck-3.5-lcdwiki/docs/img/front.png) | ![Waveshare](tapdeck-3.5-waveshare/docs/img/front.png) |
| Board | NiceMCU-32S-DEV 2.8" IPS (ESP32) | LCDwiki ES3C35P and its rebrands (ESP32-S3) | Waveshare ESP32-S3-Touch-LCD-3.5 |
| Screen | 240 x 320 | 320 x 480 | 320 x 480 |
| Body and card ledge | its own | same as 2.8 | same as 2.8 |
| Face plate | its own | its own | its own, plus two brackets |
| State | firmware runs on the board | compiles, not run on a board yet | compiles, not run on a board yet |

Each version has its own firmware, case and print files. Shared by all:

    app/       Flutter app for Android, iOS and the web: designs the cards, writes them, sets the device up
    assets/    Fonts (Inter, JetBrains Mono, both OFL) and the made-up demo album

Every push that touches `app/` builds the Android app: open the run under Actions and download
`tap-deck-android`.

## Logo

![The logo on a dark ground, on a light ground, and as the app icon](assets/logo/png/sheet.png)

The tap sign, a ring with three waves on each side. It says "tap here" and nothing
about what the card starts, so it fits music, games or anything else. It is drawn in one place, `assets/logo/logo.py`, which
writes the files in `assets/logo`, the app's launcher icons in `app/tool/icons`, and the tap sign in
the tap zone of each face plate.

| File | Use |
|---|---|
| `assets/logo/tapdeck_mark.svg` | The mark in the light ink, for dark grounds |
| `assets/logo/tapdeck_mark_ink.svg` | The mark in the dark ink, for light grounds |
| `assets/logo/tapdeck_mark_small.svg` | The mark with two waves and a heavier line, for sizes under 60 px wide |
| `assets/logo/tapdeck_mark_small_ink.svg` | The same in the dark ink |
| `assets/logo/tapdeck_icon.svg` | The app icon: the sign in white at 62% of the width of a black tile |
| `assets/logo/png/` | The same as PNG. `tapdeck_mark.png` is 200 px wide, with `2.0x` and `3.0x` copies |

- The mark stands on no tile. On the web site, on the device's screen, on the face plate and in the title of
  this page it stands before the name, as tall as the capitals; in the app it stands alone.
- Two inks only: #F2F1EC on dark, #0A0A09 on light. No other colours, tilt or outline.
- Keep a quarter of its width free around it, and do not show it under 20 px wide.
- On the case it is printed in the tap zone, with a lighter line.
- It is a plain drawing, not the NFC Forum's N-Mark or Wayfinding Mark. Those are
  trademarks with their own licence.

To change it, edit `logo.py`, run `python assets/logo/logo.py`, then `python artwork.py` in each
`case` folder, and `dart run tool/setup_platforms.dart` in `app`.

![The tap sign in the tap zone of the three face plates](assets/logo/png/on_case.png)

## Firmware updates

The app shows under Device which version runs and offers the latest one. It installs it over Wi-Fi, or
over **Bluetooth**, which needs no network and also sets the Wi-Fi. The first time a phone or computer
connects over Bluetooth it asks for the six digits on the Tap Deck's screen.

| | Wi-Fi | Bluetooth | USB |
|---|---|---|---|
| Android and iPhone app | update, Wi-Fi | update, Wi-Fi | |
| https://juano2310.github.io/tap_deck/app/ in Chrome or Edge | | update, Wi-Fi | [install page](https://juano2310.github.io/tap_deck/install/) |
| The device's own page, http://tapdeck.local | update, Wi-Fi | | |

iPhone browsers have no Bluetooth: use the app there. A device with firmware older than 0.2.0 needs the
new one once over USB.

The device takes an update only if it is complete, its checksum is right and it is for that board. If the
new version does not stay up for 15 seconds, the device starts the old one again.

### Releases

Merging a change under `tapdeck-*/firmware/tapdeck/` to `main` builds all three boards, publishes the next
version under Releases (0.2.0, 0.2.1, ...) and puts it on the web site, where the apps find it. For another
number, run Actions > Release by hand and type the version. Pull requests are only built.

One-time setup: Settings > Pages > Build and deployment > Source: **GitHub Actions**.

    tools/      check_shared.py keeps the files the three firmwares share the same (--copy copies them
                from 2.8), pack_firmware.py and build_site.py are used by the workflows
    site/       the web site (see below)

## Web site

https://juano2310.github.io/tap_deck/ is the project's site. **Design your card**, at the upper right, opens the
app at its search; the same app is at `/app/`, the USB installer at `/install/` and the latest firmware at `/firmware/`.
The Pages workflow publishes it after every change to `site/` or `app/` and after every release. If the app
does not build, the site still goes out and `/app/` says so.

    site/index.html, site.js      the page and its script (no libraries)
    site/albums.json              the albums the page shows: change this list to show others
    site/src/*.css                the stylesheet in parts: fonts, the Fox One tokens and components, the site's own layer
    site/site.css                 those parts joined:        python3 tools/site_css.py
    site/img, site/fonts          pictures and web fonts:    python3 tools/site_images.py <step ...>
    site/shots.json               where the screen and the card lie in each picture (written by site_images.py)
    site/install/                 the USB installer: esptool-js over Web Serial, in the page itself
                                  (add ?simulate to its address to walk through it without a board)
    app/tool/web/index.html       the page the app loads in, with its loading screen

To look at it on a PC: `python3 tools/build_site.py -o _site --site-url http://localhost:8000/` and
`python3 -m http.server 8000 -d _site`.

The pictures show the device idle and empty: the case is rendered from the print meshes with the UV artwork
on it, and its screen is the firmware's own idle screen, drawn by the PC harness (`host screen ...`). The
album is laid over the picture by the page: the playing screen and the card are HTML, put in perspective.
`tools/site_images.py` renders each picture a second time with the screen and the card in flat colours and
measures from that where they lie and how much of the card the ledge hides.

The albums are real ones, listed in `site/albums.json` by title and artist. When the site is built,
`tools/build_site.py` looks each up in Apple's public catalogue, the lookup the app uses, and writes the
songs, their lengths and the address of the cover into the page. The cover itself is not copied: the
visitor's browser loads it from Apple. An album that cannot be looked up is shown without a cover.
`--no-lookup` builds without asking Apple. To pin an edition, add `"apple": <album id>` to its entry.

Two things differ from Fox One on purpose. The hero picture and the version tiles carry no scrim, because
they are drawn on the page's own ground and no words lie on the device. And the three version tiles are one
size, because the three versions are one body.

---

Tap Deck is a [Risso Design](https://rissodesign.com/) project.
