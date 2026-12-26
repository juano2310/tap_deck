# Tap Deck app

Flutter app for Android, iOS and the web. It looks an album up from its share link, lays out
the front and back of the card for UV printing, writes the link to the card, and sets the
device up. It uses the Fox One theme and widgets (lib/theme, lib/widgets).

GitHub Actions builds and tests it on every push, and publishes the web build at
https://juano2310.github.io/tap_deck/app/ (the site's Connect link). The Bluetooth and update parts were written where no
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
- Apple's lookup is loaded as a script (JSONP), which Apple supports.
- The cover image and song.link have to allow cross-origin reads. If a cover does not load in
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

## Where the album details come from

- Apple Music links: Apple's public catalogue lookup (`itunes.apple.com/lookup`).
- Spotify, Tidal and Deezer links: song.link matches the album to Apple's catalogue, which gives
  the track list and a large cover without any account. Spotify's own API needs a Premium
  developer app since 2026, so it is not used. The card still plays from the service the link
  came from.
- Anything can be corrected under Edit: name, artist, cover address, track list.

## Print files

"Save print files" makes two PNGs, 1276 x 2022 px, which is 54 x 85.6 mm at 600 dpi: front
(cover, album, artist, service, track count) and back (track list). "Background" picks the
ground and is kept with the card: black with light text, white with dark text, or clear with light
text for cards that are black themselves. Keep the bottom 3 mm free of anything that
matters: the device's card ledge covers it.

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
