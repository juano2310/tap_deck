# Tap Deck app

Flutter app for Android, iOS and the web. It looks an album up from its share link, lays out
the front and back of the card for UV printing, writes the link to the card, and sets the
device up. It uses the Fox One theme and widgets (lib/theme, lib/widgets).

This code has not been compiled yet: it was written where no Flutter SDK could be installed,
and checked for syntax only. Run `flutter analyze` first and expect a few fixes.

## First run (PowerShell)

    cd app
    flutter create --platforms=android,ios,web --org dev.tapdeck --project-name tap_deck .
    dart run tool/setup_platforms.dart
    flutter pub get
    flutter analyze
    flutter test
    flutter run                 # a phone
    flutter run -d chrome       # the browser

`setup_platforms.dart` adds what the generated projects lack: the NFC permission, plain HTTP to
the device on the home network, and the app name. On iOS, add the capability "Near Field
Communication Tag Reading" to the Runner target once in Xcode.

## What each platform can do

| | Android | iOS | Web |
|---|---|---|---|
| Look an album up, design the card, save PNGs | yes | yes | yes, see below |
| Write a card with the phone's NFC | yes | yes | no |
| Write a card on the device's reader | yes | yes | yes |
| Device set-up, room, play, pause, next | yes | yes | yes |

In a browser, three things depend on other parties:

- The page has to be served over plain `http` (as `flutter run -d chrome` does, or any static
  server on your network), because browsers stop an `https` page from calling the device.
- Apple's lookup is loaded as a script (JSONP), which Apple supports.
- The cover image and song.link have to allow cross-origin reads. If a cover does not load in
  the browser, set another image address under Edit or make that card on a phone.

## Where the album details come from

- Apple Music links: Apple's public catalogue lookup (`itunes.apple.com/lookup`).
- Spotify, Tidal and Deezer links: song.link matches the album to Apple's catalogue, which gives
  the track list and a large cover without any account. Spotify's own API needs a Premium
  developer app since 2026, so it is not used. The card still plays from the service the link
  came from.
- Anything can be corrected under Edit: name, artist, cover address, track list.

## Print files

"Save print files" makes two PNGs, 1276 x 2022 px, which is 54 x 85.6 mm at 600 dpi: front
(cover, album, artist, service, track count) and back (track list). "Background" switches the
black ground off for printing on black cards. Keep the bottom 3 mm free of anything that
matters: the device's card ledge covers it.

Service logos are not included. Put the official files in `assets/brands/` (see the README
there); until then the service's name is printed in the label style.

## Layout

    lib/model/         Album, Track
    lib/services/      link parser, album lookup, device API client, phone NFC
    lib/card/          card measurements and the painter used for preview and print files
    lib/screens/       Cards, New card, Card, Edit, Program, Device
    lib/theme, widgets Fox One
    test/              parser, lookup, device client, painter and a home screen test
    tool/              platform set-up script
