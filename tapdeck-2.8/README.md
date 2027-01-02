# Tap Deck 2.8

The version with the 2.8" NiceMCU ESP32 board. Commands and paths here start from this folder.
The body and card ledge are also used by both 3.5" versions.

Tap an NFC card and the album starts on Sonos. Leave the card on the ledge while it plays or take it away:
the music plays on. A card does not start its album over while the room still has that album: it plays on, or goes
on where it was paused, also after other cards were played in other rooms. The deck knows this from the messages the
speaker sends it (to port 3400): in a network that keeps them back, the album starts over.
To start an album from the beginning, tap its card twice: after a tap of less than 3 seconds, the next one starts it over.
After a restart, a card that lies there only starts its album when the room is quiet.
The screen shows the cover, the track and the artist, with Previous, Pause or Play, and Next
along the foot.

![The device](docs/img/hero.png)

The case is a soft wedge meant to sit next to a speaker. One 14 mm radius is used for every
big curve: the four upright corners, the two top corners, and the top rolling over into the
back, so the face reads as a rounded rectangle with four matching corners. No screw shows from
the front, the top or the back. Print it in one matte colour, black or white.

![In white](docs/img/hero_white.png)

## How it works

Each card holds one thing: the album's share link, stored as a standard NFC link record. The
link itself says which service it is (Spotify, Apple Music, Tidal or Deezer) and which album.
Tapping the same card on a phone opens the album in that service's app.

The ESP32 talks to the speakers directly on the home network, on the same local interface the
Sonos apps and Home Assistant use. There is no server, no cloud and no account in between. On a
tap it reads the link, replaces the room's queue with the album and presses play, which takes
about a second before the speaker starts buffering.

A card can also start a game on a MiSTer: see [Games on a MiSTer](../README.md#games-on-a-mister).

The music service has to be added in the Sonos app already. The device asks the speaker to
play from the account that is there.

## What is in this folder

    case/        Parametric case (CadQuery), print files (STL, STEP), UV artwork for the face
    firmware/    ESP32 firmware, a ready-built image, and a host harness that tests it on a PC
    ../app/      Flutter app: makes the card artwork, programs cards, sets the device up
    ../assets/   Fonts (Inter, JetBrains Mono, both OFL) and the made-up demo album
    docs/img/    Renders and screen images

## Parts

| Qty | Part | Notes |
|---|---|---|
| 1 | NiceMCU-32S-DEV_2.8IPS | The board you have |
| 1 | PN532 NFC module V3 or V4 | The red 42.7 x 40.4 mm board. Set its switches to I2C: 1 on, 2 off |
| 1 | 4-wire cable, 1.25 mm pitch plug | For the board's I2C connector. The maker's manual lists a 20 cm one in the kit, your listing does not, so you may need to buy a pack |
| 1 | USB-C ribbon extension: 90-degree plug to female "Type-C 3.1 Through" socket | The one used on Open Clock. 5 to 15 cm of ribbon; 5 or 10 cm is the easy choice |
| - | NTAG215 cards, credit-card size | NTAG213 and 216 also work. White for a printed background, black for a clear one |
| 2 | M3 x 12 countersunk screw | Face plate, up through the base |
| 9 | M3 x 6 pan-head screw | 4 display board, 2 reader, 2 card ledge, 1 socket clamp |
| 4 | Clear silicone push-in feet, 5 mm size | 8.5 mm head, 3 mm thick, 7.5 mm barbed stem. The same ones as on the screw dispenser |
| 2 | 4.7 k resistor | Only if the reader is not found: SDA and SCL to 3V3 |

## Wiring

One cable, from the board's connector marked I2C to the PN532's 4-pin row.

| Board I2C connector | PN532 |
|---|---|
| 3V3 | VCC |
| IO21 | SDA |
| IO22 | SCL |
| GND | GND |

The touch screen uses the board's other I2C bus, so the two never share wires. The board's
I2C connector is on its left edge seen from the front; the cable runs behind the board to the
reader on the right.

## Volume knob (optional)

![The case with the knob](docs/img/volume_knob.png)

A knob on the right side: turn it for the volume, press it for the [menu](#menu). It fits all three versions
and replaces only the body, so the face plate and the card ledge stay as they are. A group of rooms is turned up
and down together. The firmware finds the knob by itself.

The knob is 36 mm across and stands 13 to 15 mm off the side. Two encoder boards fit, each with its own body and
knob. The firmware tells them apart. The parts for the Modulino Knob have been printed and fit; those for
Adafruit's board have not been printed yet.

**Adafruit I2C rotary encoder breakout**

| Qty | Part | Notes |
|---|---|---|
| 1 | Adafruit product 5880 | The one with the encoder fitted. Product 4991 is the same board without it |
| 1 | STEMMA QT / Qwiic cable with bare or socket ends, 15 cm or longer | Red 3V3, black GND, blue SDA, yellow SCL |
| 4 | M2 x 6 screw | Through the board's corner holes into the posts |
| 1 | Body: `case/out/3mf/tapdeck-body-volume-knob.3mf` | Instead of `tapdeck-body.3mf` |
| 1 | Knob: `case/out/3mf/tapdeck-volume-knobs.3mf` | Two sizes. Measure the shaft from the encoder's metal body to its end, and use the one that fits: 15 or 20 mm. The one for 15 mm is 5 mm less tall |

Join the cable's four wires to the same four pads of the PN532 as the reader's own: they share them. Use a socket on
the board's rear edge. The encoder's nut and washer are not used.

**Arduino Modulino Knob**

| Qty | Part | Notes |
|---|---|---|
| 1 | Arduino Modulino Knob, ABX00107 | Pull its white knob off |
| 1 | Qwiic cable with pin ends, 15 cm, such as Adafruit 4209 | From one of the board's white sockets to the display board's GND, 3V3, SDA and SCL |
| 1 | Qwiic cable with socket ends, 15 cm, such as Adafruit 4397 | From the other white socket to the reader's pins |
| 4 | M3 x 6 screw | Through the board's corner holes into the posts |
| 1 | Body: `case/out/3mf/tapdeck-body-volume-knob-modulino.3mf` | Instead of `tapdeck-body.3mf` |
| 1 | Knob: `case/out/3mf/tapdeck-volume-knob-modulino.3mf` | Print this first and try it on the shaft |

Nothing is soldered on the knob board. The reader's wires come off the display board and go to the knob board, which
passes everything on: its two sockets are the same four lines. Black is GND, red 3V3 (VCC on the reader), blue SDA
(orange on some cables) and yellow SCL. The board goes in with its row of four pads away from the face plate. The row
can take a pin header instead of a cable; from the back, with the pads at the top, it is SCL, SDA, 3V3 and GND from
left to right.

For both: put the board in before the face plate, with the encoder towards the wall and the shaft through the hole.
Push the knob on last. `case/volume_knob.py` and `case/volume_knob_modulino.py` make these parts. For a tighter or
looser knob, change `SHAFT_D` and `SHAFT_FLAT` at the top of the first one: both use them.

### Menu

Pressing the knob opens the menu, whatever plays. Turn to go from row to row, press to take one. Without a knob, tap
the cover of the song that plays, then the rows. While a game runs as well, that tap shows the game instead.

| Row | What it does |
|---|---|
| Room | Shows the list of rooms: the music cards play there from then on |
| Shuffle | On or Off, changed with one tap or press. The song that plays goes on, and those after it come in mixed order. It stays on for the next cards until it is turned off. Not there while a line-in, the TV or a radio station plays |
| Show game, Show music | Brings the other one to the front. Only there while a game and music run at once |
| Brightness | How bright the screen is: High (as it comes), Medium, Low or Night. It changes at once, and the page stays open to try another |
| Use for | Music, games or both. Only there once the [MiSTer's address](../README.md#games-on-a-mister) is saved. A change restarts the Tap Deck |
| Wi-Fi | New network: restarts and opens `TapDeck-Setup`, to join with a phone. The old network is kept until a new one is given; to go back to it, press the knob or tap the upper right corner |

Under the rows are the device's address and its version, when there is room for them. Left alone for 30 seconds, the
menu closes by itself. Play and pause are on the screen.

The brightness can also be changed on http://tapdeck.local and in the app, under Device. For other programs:
`POST /api/brightness` with `level` (`high`, `medium`, `low` or `night`); `GET /api/status` has `brightness`. How much
light each level gives is `BACKLIGHT_PERCENTS` in `config.h`.

Shuffle is the room's own, the same as in the Sonos app: turned on or off there, it changes here too. It is also in the
Tap Deck app, under Device. For other programs: `POST /api/shuffle` with `state` (`on` or `off`); `GET /api/status` has `shuffle`.

The volume is in the app too, under Device, with or without a knob. For other programs: `POST /api/volume` with `level`
(0 to 100) sets it for the room and the rooms grouped with it; `GET /api/status` has `volume`, which is -1 while the
speaker has not said it. The speaker is asked for it every five seconds, and only while something reads the status.

## Printing

### Bambu Lab H2D project files

`case/out/3mf/` has three Bambu Studio projects, one per plate. Open one, pick your filament,
slice and print. Each opens with the stock presets **Bambu Lab H2D 0.4 nozzle** and
**Bambu PLA Matte @BBL H2D**, on the textured PEI plate, with the parts already in their
printing position and no supports.

| File | What | Process | Changed from stock | Estimate |
|---|---|---|---|---|
| `tapdeck-body.3mf` | Body | 0.16mm Standard @BBL H2D | 4 wall loops, seam at the back | 3 h 40 min, 166 g |
| `tapdeck-face-plate-ledge.3mf` | Face plate, card ledge | 0.20mm Standard @BBL H2D | 4 wall loops, 7 bottom and 8 top layers | 1 h 19 min, 61 g |
| `tapdeck-usb-socket-test.3mf` | USB socket test piece, optional | 0.16mm Standard @BBL H2D | 4 wall loops, seam at the back | 23 min, 8 g |

Why those changes: four wall loops make the screw posts and bosses solid, which is what the M3
screws bite into. Every hole a screw cuts its thread in opens with a small cone, 0.7 mm deep,
which centres the screw as it starts. The finer 0.16 mm layers are for the body's rounded top and corners. Seven
bottom and eight top layers make the 3 mm face plate solid right through. The test piece uses
the body's settings so its fit is the body's fit.

The files were written by Bambu Studio 2.9.2 (its command line), from the STL files next to
them, by `print/build_3mf.py`. That script also opens each finished file again, compares every
preset value in it with Bambu's own H2D presets, slices it, and reads the sliced toolpaths: no
printed line may run 14 mm or more with nothing under it. The estimates above are from that
slice. An older Bambu Studio will say the file comes from a newer version.

![Map of the printed parts](docs/img/parts.png)

### The top of the opening

The body prints standing up, so the frame above the opening hangs over the hollow. The first
body printed (25 December 2026) failed there: the ledge under the plate's top edge and the lip
its tongue hooked under both started in mid-air along the whole top, 124 and 110 mm long, and
came out as loose strands. Bambu Studio gave no warning, because it calls such a line an outer
wall, not an overhang.

Two changes fix it, and a body from before them does not fit a plate from after:

- Inside, a roof now runs from the back wall up to the top edge of the opening at 45 degrees,
  so the frame is printed on top of plastic all the way.
- The plate's long tongue is now nine teeth, 6 mm wide and 12 mm apart, each in its own pocket.
  Between pockets the lip is solid. Over a pocket it bridges 7 mm.

![Section through the top of the body](docs/img/top.png)

Two checks now guard this. `case/printcheck.py` goes through each STL layer by layer and fails
on any layer that starts in mid-air or bridges more than 12 mm; `case.py` runs it on every
part. `print/build_3mf.py` does the same on Bambu Studio's own toolpaths. Both report the
failed body's two lines when run on it, and pass the new parts.

| File | Orientation | Notes |
|---|---|---|
| `case/out/body.stl` | Standing on its base | No supports. 152 x 97 x 109 mm |
| `case/out/face_plate.stl` | Front face on the bed | No supports. This is the UV-printed part. 145 x 122 x 20 mm with its two screw blocks |
| `case/out/card_rail.stl` | Front face on the bed | Fitted after UV printing |
| `case/out/usb_socket_test.stl` | As it is | Optional. A 29 x 28 x 19 mm piece of the body around the USB-C socket, to try the socket and its clamp screw before printing the body |

The base has four 5.0 mm holes for the push-in feet. Each stem goes through the base, which is
3 mm thick there, and its barbs catch on the inside. If your printer makes the holes tight or
loose, change `FOOT_HOLE` at the top of `case/case.py` and rebuild.

Matte PLA or PETG in black or white suits the shape best. Body, plate and ledge should be the
same filament.

### UV printing the face plate

The face plate is flat on purpose, and its graphics are UV printed. The artwork is in
`case/out/uv/`, all at true size: the page is the plate's outline, 145.2 x 120 mm, seen from
the front.

![The artwork with the plate's outline, window and ledge over it](docs/img/uv.png)

What is on it: a label over the screen, the mark and the name under it with the Risso Design logo below, and the
card zone. Corner marks frame the place a card rests, and the tap sign from the [logo](../README.md#logo) marks
where the reader sits behind the plate. A resting card covers everything but the corner marks and the label. The
label capitals are 3.1 mm tall and the name's are 4.0 mm, with the mark as tall. The capitals of
RISSO DESIGN are 1.7 mm.

| File | Use |
|---|---|
| `face_plate_uv_print.svg` | The file to print on a black plate: one page holding one image, 1200 dpi |
| `face_plate_uv.pdf` | The same page as a PDF |
| `face_plate_uv_color.png` | The same image on its own. Its dpi tag gives the true size |
| `face_plate_uv_white_ink.png` | White-ink layer, for printers that cannot make their own |
| `face_plate_uv_vector.svg` | The same artwork as filled shapes, for editing only |
| `face_plate_uv_guide.svg` | The artwork with the plate's outline, window and holes over it, to check on screen |
| `face_plate_uv_white_plate_*` | The same set in dark ink, for a white plate |

Print the one-image file, not the vector one. On the Fox One case, xTool Studio laid no white
ink under vector shapes, so the white text printed as nothing and the greys came out dark. The
image gets the white layer. On the xTool Studio side it is the same routine as for that case:
import `face_plate_uv_print.svg`, check it is 145.2 x 120 mm, ink mode White + Color with at
least two white layers on black plastic, and make sure the white covers the grey
corner marks as well as the white text.

Two practical points. A smooth build plate gives the sharpest small lettering; the 3MF project
is set to the textured plate, so change it there if you have a smooth one. And the plate does
not lie flat on its back: the two screw blocks stand 17 mm proud, so it needs a
small prop, `case/out/3mf/tapdeck-uv-rig.3mf`. The plate stands on its two screw blocks, and the prop goes under
the top edge, right of the middle, until its lip meets the teeth. One prop fits all three versions. The face lies
20 mm above the bed. Print the plate before the ledge goes on.

Everything is driven by the numbers at the top of `case/case.py`. Run `python case.py` to
rebuild the files; it also runs the fit checks and stops if two parts collide.

## Assembly

1. Solder the four wires to the PN532 and set its switches to I2C.
2. Screw the display board to the four posts on the back of the face plate, USB-C at the
   bottom, with four M3 x 6. The glass sits in the shallow pocket behind the window.
3. Lay the PN532 on its two posts, parts facing you, between the two corner guides, and screw it
   down through its own two holes with M3 x 6. Plug the cable into the board's I2C connector.
4. After UV printing, push the card ledge's two pegs through the plate from the front and fix
   each from behind with an M3 x 6. The washers for these screws are part of the plate. Plates
   from before this change used six small printed tabs instead; those still work.
5. Push the socket end of the USB-C ribbon into the tunnel at the back of the body, from the
   inside, until its face is level with the back. Pinch it with one M3 x 6 up through the
   hole in the base. Stop when the socket no longer slides; the screw head ends up inside its
   recess.
6. Plug the 90-degree end into the board so the head stands off the back of the board, and let
   the ribbon arch up behind it.
7. Hold the face plate about 10 degrees open, slide its top edge up under the top of the
   frame, then close it like a lid. The nine teeth along the plate's top edge are now hooked
   under the frame.
8. Turn the device over and fix the plate with two M3 x 12 countersunk through the two holes
   near the front of the base. They thread into the blocks on the back of the plate. Snug is
   enough.
9. Push the four feet into the holes in the base until the heads sit flat. The case then
   stands 3 mm off the desk.

![The plate going in](docs/img/fit.png)

![Underside: four feet, two plate screws at the front, the socket clamp screw at the back](docs/img/under.png)

![Back of the face plate](docs/img/inside.png)

### The USB-C socket

The socket sits low at the back, 12 mm above the desk and straight behind the board's own
port, so the ribbon stays flat and needs no twist. The clamp screw is reached from underneath,
so the socket can be moved in or out later without opening the case.

![Section through the case at the socket, and the back](docs/img/usb.png)

The sizes are the ones the Open Clock case was drawn with: a socket barrel 12.5 x 6.8 mm
across with 0.35 mm of room each side, and a plug head up to 11 mm wide that reaches 6.5 mm
out of the port and stands 20 mm off the board. If your caliper says otherwise, change
`COUPLER_W`, `COUPLER_H` and `PLUG_HEAD` at the top of `case/case.py`. `SOCKET_X` moves the
socket sideways (`BODY_W / 2` centres it, at the cost of a twist in the ribbon).

| Ribbon | How it lies | Room to the board |
|---|---|---|
| 5 cm | A low arch behind the plug, 22 mm high | 15 mm |
| 10 cm | An arch 49 mm high | 4 mm |
| 15 cm | An arch 67 mm high, leaning back | 9 mm |
| 20 cm or more | Does not fit as one arch. Fold it once | - |

The clamp screw sits 10 mm in from the back face, so the barrel has to be at least 12 mm long.

## Firmware

Install it from https://juano2310.github.io/tap_deck/install/ in Chrome or Edge, or with the board
on USB (PowerShell):

    powershell -ExecutionPolicy Bypass -File firmware\flash.ps1

The script gets the latest release (or, with `-Local`, takes the image in `firmware/build`), finds esptool (Arduino's copy, or Python's, which it installs if missing), finds the
board's COM port, and writes the image. Add `-Port COM5` to name the port or `-DryRun` to see
the command only. `-Update` keeps the saved Wi-Fi, room and Bluetooth pairings.
By hand, the full image is:

    py -m pip install esptool
    py -m esptool --chip esp32 --port COM5 --baud 460800 write_flash 0x0 firmware\build\tapdeck-2.8-full.bin

To build it yourself, open `firmware/tapdeck/tapdeck.ino` in Arduino IDE 2 with the esp32
core 3.3.13, board "ESP32 Dev Module", partition scheme "Minimal SPIFFS (1.9MB APP with OTA)".
It needs the library NimBLE-Arduino 2.6.1. Or with arduino-cli:

    arduino-cli lib install NimBLE-Arduino@2.6.1
    arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs firmware\tapdeck
    arduino-cli upload -p COM5 --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs firmware\tapdeck

`firmware/platformio.ini` is there for PlatformIO, but that route has not been built.

The serial port at 115200 baud logs what the device does: joining Wi-Fi, rooms found, each
card read, each play request and its result, each event from the speaker and each cover.

### Song changes

The device subscribes to the speaker's own events (UPnP, on port 3400 of the device), so the speaker
says at once when another song starts or the music stops. Every five seconds the device also asks
where in the song it is. When no events get through, which some networks cause, it asks every second.

Next and Previous go through the songs on the screen: the title and the cover change with every tap, and
the music plays on meanwhile. Half a second after the last tap the speaker is sent to the song on the
screen, in one request however many songs away it is (`songs.cpp`). Back at the song that plays, nothing
is sent. The speaker lists its queue for this: the deck keeps the five songs before and the five after the
one on the screen, and asks for more as one goes on. The list is only used as long as it agrees with what
the speaker says plays now and next; in mixed order one speaker was seen to give it as it plays. Where it
does not agree, or a phone sends the music, each tap goes to the speaker and the screen follows it.

Seven covers are kept ready: the one on the screen and those nearest to it, before and after. The songs
of an album share one. A kept cover is drawn in about 0.05 s, where fetching one takes a second or two.
Without a list to go by they are those of the next song and of the last three that played.

The covers lie in the 128 KB of flash that the partition table sets aside for files and the firmware
does not use, at 4 bits per pixel: 18 KB each in place of 74 (`covers.cpp`). Flash wears with writing,
but a cover is only written when another album comes into reach, not for every song.

### Covers

The speaker says where the cover of the playing song is: a path on the speaker itself, or a whole
address on the internet (Amazon Music, for one). The device fetches it from there. From the picture
servers it knows (Apple, Amazon, Deezer, Tidal) it asks for a picture of the size of the square, so
192 pixels are loaded and not 600 or 3000. It asks over plain http where the server allows that, and
over https, without checking the certificate, where it does not: a secure connection costs this
board some 40 KB of memory and a second or two, and a cover is a public picture.

The decoder reads plain (baseline) JPEGs only. Amazon sends larger files as progressive ones, so
it is asked for a lower quality, which comes plain. `http://tapdeck.local/api/status` shows the
last try under `cover`: who was asked, the HTTP status, the decoder's code (0 is drawn, 8 is a
progressive file) and the time it took, and under `memory` how much is free.

### Wi-Fi strength

Left alone, the radio library of this ESP32 turns its own transmit power down with every packet it
sends. After two minutes the router hardly hears the board: requests take seconds or are lost, while
the signal the board receives looks as good as ever. `radio.cpp` stops that. The `[health]` line on
the serial port shows how far the power has moved, `power +0` when all is well.

That keeps the power where it was at the start, and the start can be too low. The chip measures 24
settings as it starts, and on some boards that fails: others measured such boards at 10 to 25 dB
weaker than they could be. The same line, and `radio` in `http://tapdeck.local/api/status`, show the
highest of the 24 as `calibration`: about 27 to 30 on a healthy board, 57 or more when it failed.

The board this was built with (ESP32-D0WD-V3, revision 3.1) fails every time: 57 on 13 starts out of
13, by reset and by unplugging, also with the radio's saved calibration cleared first. It works all
the same: music, covers and touch, and 55 minutes without a restart or a lost connection. How strong
the router hears it was not measured. If yours shows 57 and has trouble, put it nearer to the router.

The firmware shows the number and does not correct it. The known way is to write the settings of a
healthy board over the failed ones in memory. They have to come from a board of the same design, or
it may send too strongly, and there is none to take them from. Thanks to Reinhard-M, who reported
[the problem](https://github.com/espressif/esp-idf/issues/19621) to Espressif and told us what to
look for.

### Updates, Bluetooth and versions

See [Firmware updates](../README.md#firmware-updates).

### First start

In the app, open Device, then Bluetooth, and pick the network. Without the app: with no Wi-Fi saved the device opens the network **TapDeck-Setup** and shows the page address
on its screen. Join it, open http://192.168.4.1, enter the home network and it restarts. It
then finds the speakers; with one room it picks it, with several it shows "No room" and the
Room row on the screen opens the list. After that it is reachable at http://tapdeck.local and
at the address on its screen.

### Screens

![Screens](docs/img/screens.png)

These images are drawn by the firmware's own drawing code, compiled for the PC.

On the real panel the backlight shows through dark areas as a blue glow. The screens allow
for that: larger and heavier text (nothing under 14 px but the address), a pure black ground, lighter greys and
rules, and a 192 px cover to make room for the song title. Sizes are in
`firmware/tools/mkfonts.py`, colours in `firmware/tapdeck/gfx.h`.

### If something is off

| What you see | Change |
|---|---|
| Blue dots look orange, covers have wrong colours | `LCD_BGR` to 1 in `config.h` |
| "No reader" on the idle screen | Right after an update or a restart: take the power off for a few seconds, the reader can hang when it is interrupted. Otherwise check the PN532 switches and wiring; add the two 4.7 k pull-ups |
| "Card not read.", or a card is only noticed when it is moved about | The reader hears it badly where it lies. The serial log says how often a resting card is seen (`card seen in 118 of 120 looks`). If that is few, try other values for `NEAR` in `nfc.cpp` |
| "The speaker refused it." | Add the service in the Sonos app; check the album is available in your country |
| "No MiSTer" on the idle screen, or "MiSTer not reachable." | Is it on, with Zaparoo Core running? Check the address under Use for on http://tapdeck.local |
| "Game not found." | Build the media database again in Zaparoo; compare the card's text with the one Zaparoo shows for the game |
| The cover stays a grey square with the album name | See `cover` in `http://tapdeck.local/api/status`: `http` -1 is a server that was not reached, `decode` 8 a progressive JPEG and 6 a PNG, which the small decoder cannot read |

## The app

See `../app/README.md`. It makes the card artwork from the album link and programs the card.

![Card artwork](docs/img/cards.png)

## What has been checked, and what has not

Checked here: the case parts do not collide with each other, the board, the reader, the USB-C
plug head, its socket or a 5, 10 or 15 cm ribbon; the plate can be slid and hinged into the
frame without touching it on the way; every layer of every part is held by the one below or
bridges 12 mm at most, in the STL and in Bambu Studio's toolpaths; and the print meshes are
closed. The firmware compiles for the ESP32
(88 % of the program space, 78 KB of static RAM). The text it sends to the
speaker for a share link matches the SoCo library byte for byte for Spotify, Apple Music, Tidal
and Deezer. The cover decoder, the card data format, the room list reader and every screen
were run on a PC (`sh firmware/host/run_tests.sh`).

The firmware runs on the real board and follows a real speaker: song changes, covers and Wi-Fi
strength were timed there, with speakers' own covers, for some minutes at a time.

Games: the part that talks to the MiSTer was run on a PC. Against a real MiSTer it connected, asked what runs and
stayed connected; starting, stopping, covers and every kind of failure were tried against a made-up Zaparoo. On a Tap
Deck itself no game has been started yet, and the memory left with both uses on has not been measured.

Next and Previous going ahead of the speaker: run on a PC, the whole firmware against a made-up speaker, and on the 3.5"
Waveshare board with a real one. Not yet on this board, which has much less memory.

Not checked: touch and the reader on real hardware, shuffle, covers from the internet with the
cover store, a phone connected over Bluetooth while music plays, updates and the return to the
old version after a bad one. `flash.ps1 -Update` was run in PowerShell 7 on Linux only. The app's web and Android builds are
made by GitHub Actions; the iPhone build has not been made. The position of the display glass on its board (7.7 mm from the top edge) was
measured from photos and can be off by 0.7 mm; the window leaves 0.5 mm of slack. Measure the
board's mounting holes (3.70 and 4.08 mm from the edges in the maker's drawing) before
printing the full plate. The body has been printed once, in its first form, and failed at the top
of the opening (see Printing); the new form has not been printed. Nor has the hidden plate
fixing: the teeth have about 0.3 mm of free lift before they catch, and the frame around the plate is thin at its very top
edge (1 mm of flat left after the rounding). The USB-C socket and plug sizes are the estimates from the Open
Clock model, taken from photos there; `usb_socket_test.stl` is the quick way to confirm them.

## Sources

- Board pins and drawings: https://github.com/NiceMCU-01/NiceMCU-32S-DEV_2.8IPS
- Sonos share-link formats: https://github.com/SoCo/SoCo (soco/plugins/sharelink.py)
- JPEG decoder: TJpgDec by ChaN, in `firmware/tapdeck/tjpgd.c`
- Style: the Fox One design system and the Fox One app's theme and widgets
