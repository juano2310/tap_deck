<h1>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo/tapdeck_mark_small.svg">
    <img src="assets/logo/tapdeck_mark_small_ink.svg" height="23" align="absmiddle" alt="">
  </picture>
  Tap Deck
</h1>

Tap Deck plays an album on your Sonos speakers when you place a card on it. It is a small device with a touch screen and
an NFC reader, in a 3D-printed case. This repository has everything to build one: the case and print files, the
firmware, and the app that makes the cards.

![The device from the front, with an album card on its ledge](tapdeck-3.5-waveshare/docs/img/front.png)

## The device

**Cards.** Each card holds the link of one album or playlist. Place it on the ledge and the music starts. Leave the card
there while it plays or take it away: the music plays on. A card can also start a [game on a MiSTer](#games-on-a-mister).

**Screen.** It shows the cover, the song, the artist and the album, with Previous, Pause or Play, and Next. Tap Next or
Previous as often as you like: the screen goes along with every tap, and the music changes when you stop. When the room
plays a line-in, the TV or a radio station, it shows the name of that. The [menu](tapdeck-3.5-waveshare/README.md#menu) has the room,
shuffle, brightness and Wi-Fi.

![The screens](tapdeck-3.5-waveshare/docs/img/screens.png)

**Volume knob.** Optional, on the right side. Turn it for the volume, press it for the menu.

![The device with the volume knob](tapdeck-3.5-waveshare/docs/img/volume_knob.png)

**No server in between.** The device talks to the speakers directly over the home network. It needs no account of its
own: the speaker plays from the music service that is already in your Sonos app.

| | |
|---|---|
| Board | [Waveshare ESP32-S3-Touch-LCD-3.5](https://www.waveshare.com/product/esp32-s3-touch-lcd-3.5.htm): 3.5" touch screen, 320 x 480, Wi-Fi and Bluetooth |
| Card reader | PN532 |
| Cards | NTAG213, 215 or 216, credit-card size |
| Music | Spotify, Apple Music, Tidal or Deezer |
| Size | 152 x 97 x 109 mm, on 3 mm feet. The face leans back at 50 degrees |
| Case | Printed in black or white, without supports. The face is UV printed. No screw shows from the front, the top or the back |
| Power | USB-C, at the back |

**A second board.** The same firmware and body also work with the [LCDwiki ES3C35P](tapdeck-3.5-lcdwiki/README.md),
another 3.5" board. It needs its own face plate, and it has not run on a real board yet.

## Build one

The [build guide](tapdeck-3.5-waveshare/README.md) goes through it step by step:

1. [Get the parts](tapdeck-3.5-waveshare/README.md#parts): the screen board, the card reader, a USB-C ribbon, four feet and fifteen screws.
2. [Print the case](tapdeck-3.5-waveshare/README.md#printing) and [the artwork on its face](tapdeck-3.5-waveshare/README.md#uv-printing-the-face-plate).
3. [Connect the reader](tapdeck-3.5-waveshare/README.md#wiring) with four wires, and [put it together](tapdeck-3.5-waveshare/README.md#assembly).
4. [Install the firmware](https://juano2310.github.io/tap_deck/install/) from the browser, over USB.
5. [Give it Wi-Fi](tapdeck-3.5-waveshare/README.md#first-start) from the app, and [make your cards](app/README.md).

The guide also says [what has been tested, and what has not](tapdeck-3.5-waveshare/README.md#what-has-been-checked-and-what-has-not).

## Files

### To print

Bambu Studio projects for the H2D, in [`tapdeck-3.5-waveshare/case/out/3mf`](tapdeck-3.5-waveshare/case/out/3mf). The estimates
are for matte PLA.

| File | What | Estimate |
|---|---|---|
| [`tapdeck-body.3mf`](tapdeck-3.5-waveshare/case/out/3mf/tapdeck-body.3mf) | Body | 3 h 40 min, 166 g |
| [`tapdeck-body-volume-knob.3mf`](tapdeck-3.5-waveshare/case/out/3mf/tapdeck-body-volume-knob.3mf) | Body for the volume knob, instead of the one above | 3 h 46 min, 167 g |
| [`tapdeck-volume-knob.3mf`](tapdeck-3.5-waveshare/case/out/3mf/tapdeck-volume-knob.3mf) | The knob | 33 min, 8 g |
| [`tapdeck-face-plate.3mf`](tapdeck-3.5-waveshare/case/out/3mf/tapdeck-face-plate.3mf) | Face plate, card ledge and the two display brackets | 1 h 28 min, 60 g |
| [`tapdeck-uv-rig.3mf`](tapdeck-3.5-waveshare/case/out/3mf/tapdeck-uv-rig.3mf) | Optional: a prop that holds the face plate level for UV printing | 15 min, 6 g |
| [`tapdeck-usb-socket-test.3mf`](tapdeck-3.5-waveshare/case/out/3mf/tapdeck-usb-socket-test.3mf) | Optional: a small piece to try the USB-C socket in | 23 min, 8 g |

For another printer, the same parts are in [`case/out`](tapdeck-3.5-waveshare/case/out) as STL, and as STEP to change them in CAD.
The LCDwiki board's face plate is in [its own folder](tapdeck-3.5-lcdwiki/case/out/3mf).

### Face artwork

In [`tapdeck-3.5-waveshare/case/out/uv`](tapdeck-3.5-waveshare/case/out/uv), at true size. Print
[`face_plate_uv_print.svg`](tapdeck-3.5-waveshare/case/out/uv/face_plate_uv_print.svg) on a black plate and
[`face_plate_uv_white_plate_print.svg`](tapdeck-3.5-waveshare/case/out/uv/face_plate_uv_white_plate_print.svg) on a white
one. The [build guide](tapdeck-3.5-waveshare/README.md#uv-printing-the-face-plate) explains the others.

### Firmware and app

Every [release](https://github.com/juano2310/tap_deck/releases) has the firmware for both boards: the `-full.bin` file is
for USB, the `-app.bin` file for an update. The web app is at https://juano2310.github.io/tap_deck/app/. For the Android
app, open the latest App run under Actions and download `tap-deck-android`.

### Folders

    tapdeck-3.5-waveshare/
      README.md              the build guide
      case/                  the case as a parametric model (CadQuery): change a number, run case.py
      case/out/              what to print: 3MF, STL, STEP and the face artwork
      print/                 makes the Bambu Studio projects and checks them
      firmware/tapdeck/      the firmware, an Arduino sketch for the ESP32-S3
      firmware/host/         runs the firmware's own code on a PC: tests, and pictures of the screens
      firmware/flash.ps1     installs the firmware over USB from Windows
    tapdeck-3.5-lcdwiki/     the same for the LCDwiki board: its firmware and face plate
    app/                     Flutter app for Android, iOS and the web: designs the cards, writes them, sets the device up
    site/                    the web site, with the USB installer
    tools/                   scripts that make the web site, the pictures and the releases
    assets/                  the logo, the icons, the fonts (Inter and JetBrains Mono, both OFL) and a made-up demo album
    docs/                    notes on YouTube Music

## Games on a MiSTer

A Tap Deck can start games on a [MiSTer FPGA](https://github.com/MiSTer-devel/Main_MiSTer/wiki) over Wi-Fi. It asks
[Zaparoo Core](https://zaparoo.org/) to do it, which has to be installed and running on the MiSTer, with its
media database built. This is off until you turn it on: a Tap Deck for music does not look for a MiSTer.

Open http://tapdeck.local, enter the MiSTer's address under **Use for** and choose:

| Use for | What it does |
|---|---|
| Music | Album cards play on Sonos. This is how it comes |
| Games | Game cards start on the MiSTer. It does not look for speakers, and the volume knob only opens the menu |
| Both | Each card goes where it belongs |

The address is a name, such as `mister.local`, or a number, which the router should then always give to the
MiSTer. Zaparoo listens on port 7497; for another one add it, as in `mister.local:8000`.

**Cards.** A game card holds one NFC text record with Zaparoo's own text for the game, `@System/Title`, for example
`@SNES/Super Metroid (region:us)`. The app finds the game on the MiSTer, designs the card and writes it: see
[Games](app/README.md#games). The Tap Deck's page writes one too: paste the text where the album link goes and choose
Write card. The Zaparoo app's cards work as well, and all of them also work on a reader at the MiSTer.

**Screen.** While a game runs, the screen shows its cover, its title and its system. **Stop** ends the game and
goes back to the MiSTer's menu; it asks first and wants a second tap, as Zaparoo does not save first. Covers are the ones
Zaparoo has for the game; without one the square names the system, or shows a game pad. The keys
are signs: a square for Stop, a note for Music.

When music plays as well, a game that starts takes the screen, and the music plays on. **Music** or a tap on the cover shows the
song, and a tap on the song's cover shows the game again. A music card brings the song to the front. Turning the
volume knob is always for the speakers; pressing it opens a [menu](tapdeck-3.5-waveshare/README.md#menu). With no game running, a tap on
the song's cover opens it too.

A card for the game that already runs does not start it again. A card that lies on the ledge when the Tap Deck
gets power starts no game, because somebody may be playing.

**Web API.** `POST /api/games` with `use` (`music`, `games` or `both`) and `mister` (the address) saves the setting and
restarts. `POST /api/play` and `POST /api/write` take the text of a game as `url`, like a link. `POST /api/game` with
`action=stop` ends the game. While music plays as well, `POST /api/show` with `what` (`game` or `music`) chooses which one
the screen shows; the app has that too. `GET /api/status` has `use`, `mister` and `game`.

**How it talks to Zaparoo.** Over one WebSocket that stays open, `ws://<address>:7497/api/v0.1`, because Zaparoo
takes plain HTTP requests only from addresses listed in its settings. It uses `run`, `stop`, `media.active` and `media.image`, and hears
`media.started` and `media.stopped`. It does not pair with Zaparoo and cannot use a connection that has to be encrypted. The
MiSTer has its own task in the firmware (`games.cpp`), so one that is slow or switched off does not hold up the music.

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

Merging a change under `tapdeck-*/firmware/tapdeck/` to `main` builds both versions, publishes the next
version under Releases (0.2.0, 0.2.1, ...) and puts it on the web site, where the apps find it. For another
number, run Actions > Release by hand and type the version. Pull requests are only built.

One-time setup: Settings > Pages > Build and deployment > Source: **GitHub Actions**.

`tools/check_shared.py` keeps the files the two firmwares share the same (`--copy` copies them from the Waveshare
version). `tools/pack_firmware.py` and `tools/build_site.py` are used by the workflows. The web site's pages
show the Waveshare version only; its installer has both boards.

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

The device and screen pictures in the README files are made by `python3 tools/readme_images.py`.

The albums are real ones, listed in `site/albums.json` by title and artist. When the site is built,
`tools/build_site.py` looks each up in Apple's public catalogue, the lookup the app uses, and writes the
songs, their lengths and the address of the cover into the page. The cover itself is not copied: the
visitor's browser loads it from Apple. An album that cannot be looked up is shown without a cover.
`--no-lookup` builds without asking Apple. To pin an edition, add `"apple": <album id>` to its entry.

One thing differs from Fox One on purpose: the hero picture carries no scrim, because it is drawn on the page's own
ground and no words lie on the device.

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

- The mark stands on no tile. On the web site, on the face plate and in the title of
  this page it stands before the name, as tall as the capitals; in the app it stands alone, and so it does on
  the device's screen, which has the name printed under it.
- Two inks only: #F2F1EC on dark, #0A0A09 on light. No other colours, tilt or outline.
- Keep a quarter of its width free around it, and do not show it under 20 px wide.
- On the case it is printed in the tap zone, with a lighter line.
- The [Risso Design](https://rissodesign.com/) logo stands under the name on the face plate only. Its drawing is in
  `assets/logo/risso.py`.
- It is a plain drawing, not the NFC Forum's N-Mark or Wayfinding Mark. Those are
  trademarks with their own licence.

To change it, edit `logo.py`, run `python assets/logo/logo.py`, then `python artwork.py` in each
`case` folder, and `dart run tool/setup_platforms.dart` in `app`.

![The tap sign in the tap zone of the face plate](assets/logo/png/on_case.png)

---

Tap Deck is a [Risso Design](https://rissodesign.com/) project.
