# Tap Deck app

Flutter app for Android, iOS and the web. It finds albums and playlists by name or share link, lays out
the front and back of the card for UV printing, writes the link to the card, and sets the
device up. It uses the Fox One theme and widgets (lib/theme, lib/widgets).

GitHub Actions builds and tests it on every push, and publishes the web build at
https://juano2310.github.io/tap_deck/app/ (the site's "Design your card" link, which adds `?new` to open the search). The Bluetooth and update parts were written where no
Flutter SDK could be installed, so the first run there is also their first compile.

## First run (PowerShell)

    cd app
    flutter create --platforms=android,ios,web --org dev.tapdeck --project-name tap_deck .
    dart run tool/setup_platforms.dart
    flutter pub get
    flutter analyze
    flutter test
    flutter run                 # a phone
    flutter run -d chrome       # the browser

`setup_platforms.dart` adds what the generated projects lack: the NFC and Bluetooth permissions, plain HTTP to
the device on the home network, the app name, the app icon (the [logo](../README.md#logo), from `tool/icons`) and the web page with the loading screen (`tool/web`). On iOS, add the capability "Near Field
Communication Tag Reading" to the Runner target once in Xcode.

## What each platform can do

| | Android | iOS | Web |
|---|---|---|---|
| Look an album up, design the card, save PNGs | yes | yes | yes, see below |
| Write a card with the phone's NFC | yes | yes | no |
| Write a card on the device's reader | yes | yes | yes |
| Room, play, pause, next over Wi-Fi | yes | yes | yes, see below |
| Wi-Fi set-up and firmware update over Bluetooth | yes | yes | Chrome and Edge |

In a browser, three things depend on other parties:

- Browsers stop an `https` page from calling the device over Wi-Fi. The published site therefore
  reaches it over Bluetooth only: Wi-Fi set-up and updates, not cards or rooms. For those, serve the
  page over plain `http`, as `flutter run -d chrome` does.
- Apple's and Deezer's catalogues are loaded as scripts (JSONP), which both support.
- The cover image, MusicBrainz and Spotify's name lookup have to allow cross-origin reads. If a cover does not load in
  the browser, set another image address under Edit or make that card on a phone.

## Wide screens

On a tablet or in a browser window the card list stays on the left and the other screens open in the
pane beside it. The list marks the card that is open, and the first screen of the pane says "Close"
where a phone says "Back". Where the pane is wide enough, a screen uses two columns: the card artwork
beside its rows, and what is playing and the rooms beside the device.

The layout follows the size of the window, not the kind of device: the list gets its own place from
720 wide and 480 high. So a phone on its side keeps one screen at a time, and an iPad in Split View
does too while its part is narrow. A screen stays open, with what was typed and with an update that
is running, when the window changes size or the tablet is turned.

The iOS project that `flutter create` makes already runs on iPad in every orientation, so there is
nothing to set up for it.

## Games

Under New card, choose Game to make a card for a [game on a MiSTer](../README.md#games-on-a-mister). The app asks
Zaparoo on the MiSTer for its games (`lib/services/zaparoo.dart`), at the address typed there or else the one the
Tap Deck has. The box art comes from the
[libretro thumbnails](https://github.com/libretro-thumbnails/libretro-thumbnails) (`lib/services/game_art.dart`), matched by
system and name; without one there, Zaparoo's own picture is used. Another image address can be set under Edit.
The back has a screenshot from the same place, and the year, developer, publisher, genre and players from
[RetroArch's database](https://github.com/libretro/libretro-database), as far as it has them, with room for a note. The card gets Zaparoo's own text for the game, as a text record.

A page from an `https` address may not connect to the MiSTer, so the published site cannot search. There, type the
card's text: `@SNES/Title`. That works in the app too.

The device screen has what the Tap Deck is for (music, games or both), the MiSTer's address, and Stop for the game
that runs. While a game and music run at once, it also chooses which of them the Tap Deck shows. Shuffle, the
volume of the room and the brightness of the Tap Deck's screen are there too.

## Firmware updates

When a Tap Deck answers over Wi-Fi, the app looks for a newer release, and again every six hours while it stays open.
If there is one, the first screen says so, and Update there installs it. A device with a build from source
(`0.0.0-dev`) is not reminded, but the Device and Bluetooth screens offer it the release.

Those two screens also install a file ("From a file"): `tapdeck-<board>-app.bin` from a
[release](https://github.com/juano2310/tap_deck/releases), an older one too, or `tapdeck.ino.bin` from a build. The app
reads the board and the version from the file (`lib/services/firmware_image.dart`), refuses one that does not fit, and
asks before it installs it.

## Where the album details come from

Under New card, choose where the card plays from, then type a name or paste a share link.

| Plays from | Search albums | Search playlists | A pasted link gives |
|---|---|---|---|
| Apple Music | Apple's public catalogue | no | albums: everything; playlists: nothing |
| Deezer | Deezer's public catalogue | yes | everything |
| Spotify | Apple's catalogue, the link from MusicBrainz | no | albums: everything MusicBrainz has; playlists: name and cover |
| Tidal | Apple's catalogue, the link from MusicBrainz | no | albums: everything MusicBrainz has; playlists: nothing |

- None of this needs an account or a key. Spotify's and Tidal's own search do, so they are not used.
- Apple's album search leaves out well known albums: "nirvana nevermind" gives tributes only. So the app
  also takes the albums of matching songs, asks Deezer which album is meant, and looks for that one among
  all albums of the artist, or by its barcode. Of the albums that have all the words in their name or
  artist, the most played comes first, going by the most played song of each on Deezer, and of an album's
  editions the one with the fewest songs. It shows the first 30.
- On a phone the search runs on Find, not while typing: the keyboard would cover the results, and Apple
  answers about twenty questions a minute.
- MusicBrainz is written by volunteers and does not know every link. When it has none for the same title
  with the same number of songs, the app opens the service's own search and asks for the link.
- When only the name of a pasted album is known, the app asks which album in Apple's catalogue it is.
- song.link did this matching before; its free API ended in 2026.
- Anything can be corrected under Edit: name, artist, cover address, description, track list.

## Print files

"Save print files" makes two PNGs, 1276 x 2022 px, which is 54 x 85.6 mm at 600 dpi: front
(cover, album, artist, service, track count) and back (track list, or a description, see below). "Background" picks the
ground and is kept with the card: white with dark text (new cards), black with light text, or clear with light
text for cards that are black themselves. Keep the bottom 3 mm free of anything that
matters: the device's card ledge covers it.

The back lists up to 40 songs of an album and up to 24 of a playlist. With more they cannot be read well,
so it has a description instead ("A playlist by ... with 100 songs from 74 artists, 5 h 33 min of music.") and "Includes songs
like:" with the five most played ones, as far as there is room. The description is made from what is known
about the songs, not looked up. How much a song is played comes from Deezer, also for the other services;
where it is not known, the first songs are named. A description typed under Edit takes the place of the
list on any card.

Service logos are not included. Put the official files in `assets/brands/` (see the README
there); until then the service's name is printed in the label style.

## Layout

    lib/model/         Album, Track
    lib/services/      link parser, album lookup, device API client, Bluetooth, firmware feed, phone NFC
    lib/card/          card measurements and the painter used for preview and print files
    lib/screens/       Cards, New card, Card, Edit, Program, Device, Bluetooth; home_screen.dart is
                       the frame that puts the list and the pane side by side
    lib/theme, widgets Fox One; fox_pane.dart has the pieces for wide screens
    test/              parser, lookup, device client, Bluetooth, updates, painter, screen and layout tests
    tool/              platform set-up script, launcher icons, and web/index.html: the page the web build
                       loads in, with its loading screen
