# Tap Deck 3.5, LCDwiki board

The same Tap Deck with a 3.5" screen, in the same body. Only the display board and the face plate
change. Commands and paths here start from this folder.

![The device](docs/img/hero.png)

**Nothing here has run on a real board yet.** The firmware compiles and its screens were drawn on a
PC. The pins and the display start-up values come from people who have this board working.

## The board

ESP32-S3 N16R8 with a 3.5" 320 x 480 IPS screen, display chip ST77922 over QSPI, USB-C. LCDwiki
makes it as **ES3C35P** (with speaker) or ES3C35P-NS; Hosyond and others sell it under their names.
Check that the listing says ST77922. Boards with another display chip need another driver.

## What to print

| Part | File |
|---|---|
| Face plate | `case/out/3mf/tapdeck35-lcdwiki-face-plate.3mf`, or `case/out/face_plate.stl`, front face down, no supports |
| Body | `../tapdeck-2.8/case/out/3mf/tapdeck-body.3mf` |
| Card ledge | `../tapdeck-2.8/case/out/card_rail.stl` |

A body that takes the plate with nine small teeth is the right one. The first body, with one long
slot along the top, does not fit.

UV artwork for this plate is in `case/out/uv/`; how to print it is in the
[2.8" README](../tapdeck-2.8/README.md). Its origin and page size are the same.

The top of a resting card is level with the top of the screen image. The screen cannot sit lower,
because the USB plug needs the room under the board, so on this plate the card ledge and the reader
sit 4.7 mm higher than on the 2.8" plate. The ledge itself is the same part.

For a volume knob on the side, print the other body: see [Volume knob](../tapdeck-2.8/README.md#volume-knob-optional).

## Differences when building it

Screws, feet, reader, cards and assembly are as in the [2.8" README](../tapdeck-2.8/README.md), except:

- **USB ribbon: 7.5 to 15 cm, 10 cm is the easy choice.** 5 cm is too short. The port is in the middle
  of the board's short side, 9 mm to the right of the socket, so the ribbon runs a little sideways.
- **The plug has little room below it:** about 1 mm to the floor with a 20 mm plug head, a size
  estimated from photos. Try the plug before you screw the plate down.
- **Reader wiring:** use the connector marked **I2C**. Go by the names printed on the board, not by
  the order of the pins.

| Board I2C connector | PN532 |
|---|---|
| 3V3 | VCC |
| SDA (IO38) | SDA |
| SCL (IO39) | SCL |
| GND | GND |

  Do not use the expansion connector (IO45, IO46). The ESP32-S3 reads those pins as it starts, and
  the reader's pull-ups could stop it from booting.

## Firmware

    powershell -ExecutionPolicy Bypass -File firmware\flash.ps1

This installs the latest release; `-Local` takes the image in `firmware/build`. Updates after that go over
Wi-Fi or Bluetooth: see [Firmware updates](../README.md#firmware-updates). Building it needs the library
NimBLE-Arduino 2.6.1.

`-Update` keeps the saved Wi-Fi and room, `-Port COM5` names the port. Then **unplug the board and
plug it in again**: the screen only resets when power is cut, and can stay black until then. After an update over Wi-Fi or
Bluetooth the screen may stay black for the same reason: cut the power once.
If the port does not appear, hold BOOT, press RESET, let go of BOOT and run it again.

If the picture is upside down with USB-C at the bottom, set `LCD_FLIP` to 1 in
`firmware/tapdeck/config.h` and build again.

To build it: arduino-cli, or Arduino IDE 2 with the same choices, and the esp32 core 3.3.13.

    arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,FlashMode=qio,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc,CDCOnBoot=cdc" firmware\tapdeck

`board.cpp`, `board.h`, `config.h`, `panel_init.h`, the layout in `ui.cpp`, the font sizes and the bus
lock in `nfc.cpp` belong to this board. The other files are copies of the 2.8" version's: make a fix
there and run `python tools/check_shared.py --copy`.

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

Checked on a PC: the plate and board fit the 2.8" body with nothing touching, also on the way in; the
plate prints without supports, in the STL and in Bambu Studio's toolpaths; the link and card tests
pass; the firmware compiles (54 % of the program space).

Not checked: anything on real hardware. Two sizes to compare with your board before printing:

- The drawing's text does not say at which end the lit area sits closer to the glass edge (4.4 or
  5.1 mm). The window is centred with 0.8 mm of margin, which covers both.
- USB-C is taken to be in the middle of the short side.

## Sources

- Pins and sizes: [LCDwiki's page](https://www.lcdwiki.com/3.5inch_ESP32-S3_Display) and its size drawing
- Display start-up values and touch protocol: [jlmeredith/ES3C35P](https://github.com/jlmeredith/ES3C35P) (MIT) and
  [tivnantu/esp32-for-fun](https://github.com/tivnantu/esp32-for-fun)
