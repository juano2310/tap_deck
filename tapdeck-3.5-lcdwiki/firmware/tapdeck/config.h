// Tap Deck 3.5 - board pins and build settings
// Board: LCDwiki ES3C35P, also sold by Hosyond and others (ESP32-S3 N16R8, 3.5" 320x480 ST77922 over
// QSPI, touch in the same chip). Pins: lcdwiki.com/3.5inch_ESP32-S3_Display and github.com/jlmeredith/ES3C35P.
#pragma once

#include "version.h"
#define BOARD_ID "3.5-lcdwiki"        // which firmware file fits this board
#define DEVICE_NAME "Tap Deck"
#define HOSTNAME "tapdeck"          // http://tapdeck.local
#define FIRMWARE_FEED "https://juano2310.github.io/tap_deck/firmware/"   // where releases are published
#define AP_NAME "TapDeck-Setup"     // network the device opens when it has no Wi-Fi

// Display (QSPI). Its reset is wired to the ESP32's own reset
#define PIN_LCD_CS 10
#define PIN_LCD_SCLK 12
#define PIN_LCD_D0 11
#define PIN_LCD_D1 13
#define PIN_LCD_D2 14
#define PIN_LCD_D3 9
#define PIN_LCD_BL 41               // backlight, active high
#define LCD_SPI_HZ 40000000         // the panel's data sheet allows up to 62.5 MHz
#define LCD_FLIP 0                  // set to 1 if the picture is upside down with USB-C at the bottom

// One I2C bus for the touch chip, the audio chip and the connector marked I2C, where the PN532 plugs in
#define PIN_I2C_SDA 38
#define PIN_I2C_SCL 39
#define I2C_HZ 100000
#define PIN_TOUCH_RST 48
#define TOUCH_ADDR 0x55
#define NFC_ADDR 0x24
// Do not move the reader to the "expansion" connector (IO45, IO46): the ESP32-S3 reads those two pins
// when it starts, and the reader's pull-ups could stop it from booting.

#define PIN_AMP_OFF 1               // speaker amplifier: high = off. Not used here
#define PIN_WS2812 40              // WS2812 on the back. Kept off

#define BACKLIGHT_FULL 100
#define BACKLIGHT_DIM 18
#define DIM_AFTER_MS (3UL * 60UL * 1000UL)   // idle screen dims after this long
