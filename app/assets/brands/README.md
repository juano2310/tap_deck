# Service logos

The card front shows the service the album plays from. Until a logo file is here, the app
prints the service's name in the label style instead.

Put the official logo files in this folder, named exactly:

    spotify.png
    apple_music.png
    tidal.png
    deezer.png

Use a light (white) version on a transparent background, at least 200 px tall. For cards with a
white background add the dark version beside it, with `_dark` in the name (`spotify_dark.png`);
without it those cards print the service's name. Each one is
drawn 3.6 mm tall at the bottom left of the card. Get them from each service's brand page and
follow its rules for size and clear space:

- Spotify: https://developer.spotify.com/documentation/design
- Apple Music: https://marketing.services.apple/apple-music-identity-guidelines

Then run `flutter pub get` and rebuild.
