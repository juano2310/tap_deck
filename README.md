# Tap Deck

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

## Firmware updates

The app shows under Device which version runs and offers the latest one. It installs it over Wi-Fi, or
over **Bluetooth**, which needs no network and also sets the Wi-Fi. The first time a phone or computer
connects over Bluetooth it asks for the six digits on the Tap Deck's screen.

| | Wi-Fi | Bluetooth | USB |
|---|---|---|---|
| Android and iPhone app | update, Wi-Fi | update, Wi-Fi | |
| https://juano2310.github.io/tap_deck/ in Chrome or Edge | | update, Wi-Fi | [install page](https://juano2310.github.io/tap_deck/install/) |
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
    site/       the USB install page
