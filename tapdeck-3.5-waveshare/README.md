# Tap Deck 3.5, Waveshare board

Tap Deck with the [Waveshare ESP32-S3-Touch-LCD-3.5](https://www.waveshare.com/product/esp32-s3-touch-lcd-3.5.htm),
in the same body as the 2.8" version. Commands and paths here start from this folder.

![The device](docs/img/hero.png)

**Nothing here has run on a real board yet.** The firmware compiles and its screens were drawn on a
PC. Pins, display start-up values, sizes and the 3D model come from Waveshare's own repository.

This is for the version **without** Waveshare's case (not the -C), and not for the 3.5**B**, which has
another display chip.

## What to print

| Part | File |
|---|---|
| Face plate and 2 display brackets | `case/out/3mf/tapdeck35-waveshare-face-plate.3mf`, or `face_plate.stl` and `bracket.stl` (twice) in `case/out` |
| Body | `../tapdeck-2.8/case/out/3mf/tapdeck-body.3mf` |
| Card ledge | `../tapdeck-2.8/case/out/card_rail.stl` |

A body that takes the plate with nine small teeth is the right one. UV artwork for this plate is in
`case/out/uv/`; how to print it is in the [2.8" README](../tapdeck-2.8/README.md).

The top of a resting card is level with the top of the screen image: on this plate the card ledge and
the reader sit 2.1 mm higher than on the 2.8" plate. The ledge itself is the same part.

For a volume knob on the side, print the other body: see [Volume knob](../tapdeck-2.8/README.md#volume-knob-optional).

## Differences when building it

As in the [2.8" README](../tapdeck-2.8/README.md), except:

- **Display:** the module has no holes to screw through from the front, only four M2 posts on its
  back. Lay it in the pocket of the plate, USB-C at the bottom. Put one bracket over the two upper
  posts and one over the two lower ones, tongues pointing outwards. Fix each with two **M2 x 6** into the
  module's posts and two M3 x 6 into the plate's posts. That is 4 x M2 x 6 more than the 2.8" version.
- **USB ribbon:** 7.5 to 15 cm, 10 cm is the easy choice. The port is 9 mm to the right of the socket, so
  the ribbon runs a little sideways.
- **Reader wiring:** to the 2 x 16 pin header, with plain jumper wires. Find the pins on
  [Waveshare's pinout](https://docs.waveshare.com/ESP32-S3-Touch-LCD-3.5).

| Pin header | PN532 |
|---|---|
| 3V3 | VCC |
| SDA (GPIO8) | SDA |
| SCL (GPIO7) | SCL |
| GND | GND |

These are the last four holes, away from the battery connector, of the row next to the board's name: SCL, SDA, GND
and 3V3, with 3V3 at the end. In the other row, at the edge of the board, the same four places are the serial port:
the reader then has power, but the screen says there is no reader.

![The face plate from behind: as printed, and with the display, its brackets and the reader fitted](docs/img/plate_back.png)

This picture is made by `case/render_back.py`.

## Firmware

    powershell -ExecutionPolicy Bypass -File firmware\flash.ps1

This installs the latest release; `-Local` takes the image in `firmware/build`. Updates after that go over
Wi-Fi or Bluetooth: see [Firmware updates](../README.md#firmware-updates). Building it needs the library
NimBLE-Arduino 2.6.1.

`-Update` keeps the saved Wi-Fi and room, `-Port COM5` names the port. If the port does not appear, hold
BOOT, press RESET, let go of BOOT and run it again. If the picture is upside down with USB-C at the
bottom, set `LCD_FLIP` to 1 in `firmware/tapdeck/config.h` and build again:

    arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,FlashMode=qio,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc,CDCOnBoot=cdc" firmware\tapdeck

Only `board.cpp`, `board.h` and `config.h` differ from the LCDwiki version, apart from comments.

### Screens

![Screens](docs/img/screens.png)

Drawn by the firmware's own drawing code, compiled for the PC. This is the design of both 3.5" versions; the 2.8" has its own.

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

## What has been checked, and what has not

Checked on a PC: plate, module, brackets and screw heads fit the 2.8" body with nothing touching, also on
the way in; the parts print without supports, in the STL and in Bambu Studio's toolpaths; the link and
card tests pass; the firmware compiles (54 % of the program space).

Checked on the board, in its printed case: it starts, the picture is the right way up, it joins the Wi-Fi, finds
the speakers and the card reader, and reads cards. A cover from a speaker is complete about 0.95 s after the board asks for
it (mean of eight, the same cover each time), of which the speaker takes about 0.6 s. The first one after a start took
1.3 to 1.5 s, and one took 3 s while the speaker was starting an album. One it has kept takes less than 0.1 s.
Next and Previous went ahead of a real speaker, forwards and back through an album: seven songs further in one request.
An update over Wi-Fi went through. Not checked: going through the songs while paused or in mixed order, the volume in the
app, where a touch lands, and the app over Bluetooth while a cover loads.

## Source

[waveshareteam/ESP32-S3-Touch-LCD-3.5](https://github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5): drawing, 3D model
and Arduino examples.
