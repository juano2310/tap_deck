# Building a Tap Deck

Everything for the device itself: parts, wiring, printing, assembly and firmware. It is made for the
[Waveshare ESP32-S3-Touch-LCD-3.5](https://www.waveshare.com/product/esp32-s3-touch-lcd-3.5.htm). Commands and paths
here start from this folder.

Tap an NFC card and the album starts on Sonos. Leave the card on the ledge while it plays or take it away:
the music plays on. A card does not start its album over while the room still has that album: it plays on, or goes
on where it was paused, also after other cards were played in other rooms. The deck knows this from the messages the
speaker sends it (to port 3400): in a network that keeps them back, the album starts over.
To start an album from the beginning, tap its card twice: after a tap of less than 3 seconds, the next one starts it over.
After a restart, a card that lies there only starts its album when the room is quiet.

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

    case/        Parametric case (CadQuery), print files (3MF, STL, STEP), UV artwork for the face
    print/       Makes and checks the Bambu Studio projects
    firmware/    ESP32 firmware, a ready-built image, and a host harness that tests it on a PC
    docs/img/    Renders and screen images
    ../app/      Flutter app: makes the card artwork, programs cards, sets the device up
    ../assets/   Fonts (Inter, JetBrains Mono, both OFL), the logo and the made-up demo album

## Parts

| Qty | Part | Notes |
|---|---|---|
| 1 | Waveshare ESP32-S3-Touch-LCD-3.5 | The one **without** Waveshare's case (not the -C). Not the 3.5**B**, which has another display chip |
| 1 | PN532 NFC module V3 or V4 | The red 42.7 x 40.4 mm board. Set its switches to I2C: 1 on, 2 off |
| 4 | Jumper wires, pin to socket, 10 to 20 cm | From the board's pin header to the reader. With a volume knob, two Qwiic cables take their place |
| 1 | USB-C ribbon extension: 90-degree plug to female "Type-C 3.1 Through" socket | The one used on Open Clock. 7.5 to 15 cm of ribbon; 10 cm is the easy choice |
| - | NTAG215 cards, credit-card size | NTAG213 and 216 also work. White for a printed background, black for a clear one |
| 2 | M3 x 12 countersunk screw | Face plate, up through the base |
| 9 | M3 x 6 pan-head screw | 4 display brackets, 2 reader, 2 card ledge, 1 socket clamp |
| 4 | M2 x 6 screw | The brackets to the display's own posts |
| 4 | Clear silicone push-in feet, 5 mm size | 8.5 mm head, 3 mm thick, 7.5 mm barbed stem. The same ones as on the screw dispenser |

The [volume knob](#volume-knob-optional) has its own short list.

## Wiring

Four wires, from the display board's 2 x 16 pin header to the PN532's 4-pin row.

| Pin header | PN532 |
|---|---|
| 3V3 | VCC |
| SDA (GPIO8) | SDA |
| SCL (GPIO7) | SCL |
| GND | GND |

These are the last four holes, away from the battery connector, of the row next to the board's name: SCL, SDA, GND
and 3V3, with 3V3 at the end. In the other row, at the edge of the board, the same four places are the serial port:
the reader then has power, but the screen says there is no reader.
[Waveshare's pinout](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5) shows them all.

## Volume knob (optional)

![The case with the knob](docs/img/volume_knob.png)

A knob on the right side: turn it for the volume, press it for the [menu](#menu). Only the body is different, so the
face plate and the card ledge stay as they are. A group of rooms is turned up and down together. The firmware finds
the knob by itself.

| Qty | Part | Notes |
|---|---|---|
| 1 | Arduino Modulino Knob, ABX00107 | Pull its white knob off |
| 1 | Qwiic cable with pin ends, 15 cm, such as Adafruit 4209 | From one of the board's white sockets to the display board's GND, 3V3, SDA and SCL |
| 1 | Qwiic cable with socket ends, 15 cm, such as Adafruit 4397 | From the other white socket to the reader's pins |
| 4 | M3 x 6 screw | Through the board's corner holes into the posts |
| 1 | Body: `case/out/3mf/tapdeck-body-volume-knob.3mf` | Instead of `tapdeck-body.3mf` |
| 1 | Knob: `case/out/3mf/tapdeck-volume-knob.3mf` | Print this first and try it on the shaft |

Nothing is soldered on the knob board. The reader's wires come off the display board and go to the knob board, which
passes everything on: its two sockets are the same four lines. Black is GND, red 3V3 (VCC on the reader), blue SDA
(orange on some cables) and yellow SCL. The board goes in with its row of four pads away from the face plate. The row
can take a pin header instead of a cable; from the back, with the pads at the top, it is SCL, SDA, 3V3 and GND from
left to right.

Put the board in before the face plate, with the encoder towards the wall and the shaft through the hole. Push the knob
on last. It is 36 mm across and stands 14 mm off the side. `case/volume_knob.py` makes both parts. For a tighter or
looser knob, change `SHAFT_D` and `SHAFT_FLAT` at its top.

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

`case/out/3mf/` has Bambu Studio projects, one per plate. Open one, pick your filament,
slice and print. Each opens with the stock presets **Bambu Lab H2D 0.4 nozzle** and
**Bambu PLA Matte @BBL H2D**, on the textured PEI plate, with the parts already in their
printing position and no supports.

| File | What | Process | Changed from stock | Estimate |
|---|---|---|---|---|
| `tapdeck-body.3mf` | Body | 0.16mm Standard @BBL H2D | 4 wall loops, seam at the back | 3 h 40 min, 166 g |
| `tapdeck-body-volume-knob.3mf` | Body for the volume knob, instead of the other one | 0.16mm Standard @BBL H2D | 4 wall loops, seam at the back | 3 h 46 min, 167 g |
| `tapdeck-volume-knob.3mf` | The knob | 0.16mm Standard @BBL H2D | 4 wall loops | 33 min, 8 g |
| `tapdeck-face-plate.3mf` | Face plate, card ledge, 2 display brackets | 0.20mm Standard @BBL H2D | 4 wall loops, 7 bottom and 8 top layers | 1 h 28 min, 60 g |
| `tapdeck-uv-rig.3mf` | Prop for UV printing the plate, optional | 0.20mm Standard @BBL H2D | - | 15 min, 6 g |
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

### The same parts as STL

| File | Orientation | Notes |
|---|---|---|
| `case/out/body.stl` | Standing on its base | No supports. 152 x 97 x 109 mm |
| `case/out/face_plate.stl` | Front face on the bed | No supports. This is the UV-printed part. 145 x 122 x 20 mm with its two screw blocks |
| `case/out/card_rail.stl` | Front face on the bed | Fitted after UV printing |
| `case/out/bracket.stl` | Flat on the bed | Print it twice |
| `case/out/body_volume_knob.stl`, `case/out/volume_knob.stl` | As they are | For the volume knob |
| `case/out/usb_socket_test.stl` | As it is | Optional. A 29 x 28 x 21 mm piece of the body around the USB-C socket, to try the socket and its clamp screw before printing the body |

The base has four 5.0 mm holes for the push-in feet. Each stem goes through the base, which is
3 mm thick there, and its barbs catch on the inside. If your printer makes the holes tight or
loose, change `FOOT_HOLE` at the top of `case/case.py` and rebuild.

Matte PLA or PETG in black or white suits the shape best. Body, plate and ledge should be the
same filament.

### The top of the opening

The body prints standing up, so the frame above the opening hangs over the hollow. Two things let it print without
supports. Inside, a roof runs from the back wall up to the top edge of the opening at 45 degrees. And the plate hooks
in with nine teeth, 6 mm wide and 12 mm apart, each in its own pocket: between pockets the lip is solid, over a pocket
it bridges 7 mm.

![Section through the top of the body](docs/img/top.png)

`case/printcheck.py` goes through each STL layer by layer and fails on any layer that starts in mid-air or bridges more
than 12 mm; `case.py` runs it on every part. `print/build_3mf.py` does the same on Bambu Studio's own toolpaths, because
Bambu Studio does not warn of such a line.

### UV printing the face plate

The face plate is flat on purpose, and its graphics are UV printed. The artwork is in
`case/out/uv/`, all at true size: the page is the plate's outline, 145.2 x 120 mm, seen from
the front.

![The artwork with the plate's outline, window and ledge over it](docs/img/uv.png)

What is on it: a label over the screen and one over the card, and under the screen the mark and the name with the
Risso Design logo below. Corner marks frame the place a card rests, and the tap sign from the [logo](../README.md#logo) marks
where the reader sits behind the plate. A resting card covers the tap sign. The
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
the top edge, right of the middle, until its lip meets the teeth. The face lies
20 mm above the bed. Print the plate before the ledge goes on.

## Assembly

1. Solder the pin row to the PN532 and set its switches to I2C.
2. Lay the display in the pocket on the back of the face plate, USB-C at the bottom. Put one bracket over its two upper
   posts and one over the two lower ones, tongues pointing outwards. Fix each with two M2 x 6 into the display's posts
   and two M3 x 6 into the plate's posts.
3. Lay the PN532 on its two posts, parts facing you, between the two corner guides, and screw it
   down through its own two holes with M3 x 6. Connect the [four wires](#wiring).
4. After UV printing, push the card ledge's two pegs through the plate from the front and fix
   each from behind with an M3 x 6. The washers for these screws are part of the plate.
5. Push the socket end of the USB-C ribbon into the tunnel at the back of the body, from the
   inside, until its face is level with the back. Pinch it with one M3 x 6 up through the
   hole in the base. Stop when the socket no longer slides; the screw head ends up inside its
   recess.
6. With a [volume knob](#volume-knob-optional): screw its board to the four posts on the right wall and connect its two
   cables, one to the display board and one to the reader.
7. Plug the 90-degree end into the board so the head stands off the back of the board, and let
   the ribbon arch up behind it. The port is 9 mm to the right of the socket, so the ribbon runs a little sideways.
8. Hold the face plate about 10 degrees open, slide its top edge up under the top of the
   frame, then close it like a lid. The nine teeth along the plate's top edge are now hooked
   under the frame.
9. Turn the device over and fix the plate with two M3 x 12 countersunk through the two holes
   near the front of the base. They thread into the blocks on the back of the plate. Snug is
   enough.
10. Push the four feet into the holes in the base until the heads sit flat. The case then
    stands 3 mm off the desk.

![The face plate from behind: as printed, and with the display, its brackets and the reader fitted](docs/img/plate_back.png)

![The plate going in](docs/img/fit.png)

![Underside: four feet, two plate screws at the front, the socket clamp screw at the back](docs/img/under.png)

### The USB-C socket

The socket sits low at the back, 12 mm above the desk. The clamp screw is reached from underneath,
so the socket can be moved in or out later without opening the case.

![Section through the case at the socket, and the back](docs/img/usb.png)

The sizes are the ones the Open Clock case was drawn with: a socket barrel 12.5 x 6.8 mm
across with 0.35 mm of room each side, and a plug head up to 11 mm wide that reaches 6.5 mm
out of the port and stands 20 mm off the board. If your caliper says otherwise, change
`COUPLER_W`, `COUPLER_H` and `PLUG_HEAD` at the top of `case/case.py`. `SOCKET_X` moves the
socket sideways.

| Ribbon | How it lies | Room to the board |
|---|---|---|
| 5 cm | Too short | - |
| 7.5 cm | An arch, its top 37 mm above the desk | 10 mm |
| 10 cm | The same, 47 mm, leaning back | 14 mm |
| 15 cm | The same, 69 mm, leaning back | 10 mm |

The clamp screw sits 10 mm in from the back face, so the barrel has to be at least 12 mm long.

### Changing the case

Everything is driven by the numbers at the top of `case/case.py`. Run `python case.py` to
rebuild the files; it also runs the fit checks and stops if two parts collide. After that, run `volume_knob.py` and
`artwork.py` in the same folder, and `print/build_3mf.py` for the 3MF files. The pictures on this page are made by
`../tools/readme_images.py`.

## Firmware

Install it from https://juano2310.github.io/tap_deck/install/ in Chrome or Edge, or with the board
on USB (PowerShell):

    powershell -ExecutionPolicy Bypass -File firmware\flash.ps1

The script gets the latest release (or, with `-Local`, takes the image in `firmware/build`), finds esptool (Arduino's copy, or Python's, which it installs if missing), finds the
board's COM port, and writes the image. Add `-Port COM5` to name the port or `-DryRun` to see
the command only. `-Update` keeps the saved Wi-Fi, room and Bluetooth pairings. Updates after that go over Wi-Fi or
Bluetooth: see [Firmware updates](../README.md#firmware-updates).

If the port does not appear, hold BOOT, press RESET, let go of BOOT and run it again. If the picture is upside down with
USB-C at the bottom, set `LCD_FLIP` to 1 in `firmware/tapdeck/config.h` and build again.

To build it yourself, with the esp32 core 3.3.13 and the library NimBLE-Arduino 2.6.1:

    arduino-cli lib install NimBLE-Arduino@2.6.1
    arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,FlashMode=qio,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc,CDCOnBoot=cdc" firmware\tapdeck

The serial port at 115200 baud logs what the device does: joining Wi-Fi, rooms found, each
card read, each play request and its result, each event from the speaker and each cover.

### First start

In the app, open Device, then Bluetooth, and pick the network. Without the app: with no Wi-Fi saved the device opens the network **TapDeck-Setup** and shows the page address
on its screen. Join it, open http://192.168.4.1, enter the home network and it restarts. It
then finds the speakers; with one room it picks it, with several it shows "No room" and the
Room row on the screen opens the list. After that it is reachable at http://tapdeck.local and
at the address on its screen.

### Screens

![Screens](docs/img/screens.png)

Drawn by the firmware's own drawing code, compiled for the PC.

Every screen but the room list is laid out like a printed card: a square picture from edge to edge, and a black
panel under it with the words.

| | |
|---|---|
| Square, 320 x 320 | The cover. Without one a line drawing on dark grey; blue with a tick when something worked, orange when it did not |
| Line under it, 3 px | How far the song, an update or the volume is. Not there when there is nothing to tell |
| Panel | A headline, one or two lines of text, and the keys as signs. Margins are 20 px |
| Text | Inter Medium 24 (headlines), 21 (songs, rooms) and 16 (the rest), with the font's own kerning; JetBrains Mono 13 and 17 for legends and addresses; Inter 60 for a code, a percentage or the volume |

Covers come in many sizes (a speaker sends 400 or 640 px, for example). Each pixel is the exact mean of the part of the
picture it covers, so round shapes stay round at any size. The covers of 24 songs around the one on the
screen are kept in the extra memory, and the names of up to 40 songs before and after it: Next and Previous go through
them at once, and the speaker follows half a second after the last tap. Text sizes are in
`firmware/tools/mkfonts.py`, colours in `firmware/tapdeck/gfx.h`, and the drawings in `../assets/icons/icons.py`.

### Song changes

The device subscribes to the speaker's own events (UPnP, on port 3400 of the device), so the speaker
says at once when another song starts or the music stops. Every five seconds the device also asks
where in the song it is. When no events get through, which some networks cause, it asks every second.

Next and Previous go through the songs on the screen: the title and the cover change with every tap, and
the music plays on meanwhile. Half a second after the last tap the speaker is sent to the song on the
screen, in one request however many songs away it is (`songs.cpp`). Back at the song that plays, nothing
is sent. The speaker lists its queue for this, and the deck asks for more of it as one goes on. The list is only used as long as it agrees with what
the speaker says plays now and next; in mixed order one speaker was seen to give it as it plays. Where it
does not agree, or a phone sends the music, each tap goes to the speaker and the screen follows it.

### Covers

The speaker says where the cover of the playing song is: a path on the speaker itself, or a whole
address on the internet (Amazon Music, for one). The device fetches it from there. From the picture
servers it knows (Apple, Amazon, Deezer, Tidal) it asks for a picture of the size of the square. It asks over plain http
where the server allows that, and over https, without checking the certificate, where it does not: a cover is a public
picture.

The decoder reads plain (baseline) JPEGs only. Amazon sends larger files as progressive ones, so
it is asked for a lower quality, which comes plain. `http://tapdeck.local/api/status` shows the
last try under `cover`: who was asked, the HTTP status, the decoder's code (0 is drawn, 8 is a
progressive file) and the time it took, and under `memory` how much is free.

### If something is off

| What you see | Change |
|---|---|
| "No reader" on the idle screen | Right after an update or a restart: take the power off for a few seconds, the reader can hang when it is interrupted. Otherwise check the PN532 switches, and that the wires are in the [right row](#wiring) of the pin header |
| The picture is upside down | `LCD_FLIP` to 1 in `config.h` |
| "Card not read.", or a card is only noticed when it is moved about | The reader hears it badly where it lies. The serial log says how often a resting card is seen (`card seen in 118 of 120 looks`). If that is few, try other values for `NEAR` in `nfc.cpp` |
| "The speaker refused it." | Add the service in the Sonos app; check the album is available in your country |
| "No MiSTer" on the idle screen, or "MiSTer not reachable." | Is it on, with Zaparoo Core running? Check the address under Use for on http://tapdeck.local |
| "Game not found." | Build the media database again in Zaparoo; compare the card's text with the one Zaparoo shows for the game |
| The cover stays a grey square with the album name | See `cover` in `http://tapdeck.local/api/status`: `http` -1 is a server that was not reached, `decode` 8 a progressive JPEG and 6 a PNG, which the small decoder cannot read |

## The app

See [the app's own page](../app/README.md). It makes the card artwork from the album link and programs the card.

![Card artwork](docs/img/cards.png)

## What has been checked, and what has not

**In CAD and in the slicer:** the parts do not collide with each other, the board, the reader, the USB-C plug head, its
socket or a 7.5, 10 or 15 cm ribbon; the plate can be slid and hinged into the frame without touching it on the way;
every layer of every part is held by the one below or bridges 12 mm at most; and the print meshes are closed.

**On a PC:** the firmware compiles (54 % of the program space). The text it sends to the speaker for a share link matches
the SoCo library byte for byte for Spotify, Apple Music, Tidal and Deezer. The cover decoder, the card data format, the
room list reader and every screen were run with `sh firmware/host/run_tests.sh`.

**On the board, in its printed case:** it starts, the picture is the right way up, it joins the Wi-Fi, finds
the speakers and the card reader, and reads cards. A cover from a speaker is complete about 0.95 s after the board asks for
it (mean of eight, the same cover each time), of which the speaker takes about 0.6 s. The first one after a start took
1.3 to 1.5 s, and one took 3 s while the speaker was starting an album. One it has kept takes less than 0.1 s.
Next and Previous went ahead of a real speaker, forwards and back through an album: seven songs further in one request.
An update over Wi-Fi went through. The volume knob is built and works.

**Not checked:** going through the songs while paused or in mixed order, the volume in the app, where a touch lands, and
the app over Bluetooth while a cover loads. The part that talks to the MiSTer connected to a real one from a PC and asked
what runs; starting, stopping, covers and failures were tried against a made-up Zaparoo. The app's web and Android builds
are made by GitHub Actions; the iPhone build has not been made. The body without the hole for the knob has not been
printed in its present form.

## Sources

- Board: [waveshareteam/ESP32-S3-Touch-LCD-3.5](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5): drawing, 3D
  model and Arduino examples
- Sonos share-link formats: https://github.com/SoCo/SoCo (soco/plugins/sharelink.py)
- JPEG decoder: TJpgDec by ChaN, in `firmware/tapdeck/tjpgd.c`
- Style: the Fox One design system and the Fox One app's theme and widgets
