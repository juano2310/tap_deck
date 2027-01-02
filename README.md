<h1>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="assets/logo/tapdeck_mark_small.svg">
    <img src="assets/logo/tapdeck_mark_small_ink.svg" height="23" align="absmiddle" alt="">
  </picture>
  Tap Deck
</h1>

Tap an NFC card and the album starts on Sonos. Leave the card on the ledge while it plays or take it
away: the music plays on. The
screen shows the cover, the song, the artist and the album, with Previous, Pause or Play, and Next.
Tap Next or Previous as often as you like: the screen goes along with every tap, and the music changes when you stop.
When the room plays a line-in, the TV or a radio station, it shows the name of that, with an icon
where there is no cover.
A card can also start a [game on a MiSTer](#games-on-a-mister).

![The device from the front, with an album card on its ledge](tapdeck-3.5-waveshare/docs/img/front.png)

It is built around the [Waveshare ESP32-S3-Touch-LCD-3.5](https://www.waveshare.com/product/esp32-s3-touch-lcd-3.5.htm),
a 3.5" touch screen with Wi-Fi and Bluetooth, and a PN532 card reader, in a printed case. A
[volume knob](tapdeck-3.5-waveshare/README.md#volume-knob-optional) on its side is optional.

The same firmware and body also work with another 3.5" board, the [LCDwiki ES3C35P](tapdeck-3.5-lcdwiki/README.md).
That version has not run on a real board yet.

**To build one, start with the [build guide](tapdeck-3.5-waveshare/README.md):** parts, wiring, printing, assembly,
firmware and what has been tested.

    tapdeck-3.5-waveshare/   the device: firmware, case, print files and the build guide
    tapdeck-3.5-lcdwiki/     the version for the LCDwiki board: firmware and face plate
    app/                     Flutter app for Android, iOS and the web: designs the cards, writes them, sets the device up
    assets/                  Fonts (Inter, JetBrains Mono, both OFL), the logo, the icons and the made-up demo album
    site/, tools/            the web site, and the scripts that make it, its pictures and the releases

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

---

Tap Deck is a [Risso Design](https://rissodesign.com/) project.
