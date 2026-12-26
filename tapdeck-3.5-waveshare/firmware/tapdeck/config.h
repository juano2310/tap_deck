// Tap Deck 3.5 - board pins and build settings
// Board: Waveshare ESP32-S3-Touch-LCD-3.5 (ESP32-S3R8, 16 MB flash, 3.5" 320x480 ST7796 over SPI, FT6336 touch).
// Pins and start-up values: the maker's examples, github.com/waveshareteam/ESP32-S3-Touch-LCD-3.5
#pragma once

#include "version.h"
#define BOARD_ID "3.5-waveshare"        // which firmware file fits this board
#define DEVICE_NAME "Tap Deck"
#define HOSTNAME "tapdeck"          // http://tapdeck.local
#define FIRMWARE_FEED "https://juano2310.github.io/tap_deck/firmware/"   // where releases are published
#define AP_NAME "TapDeck-Setup"     // network the device opens when it has no Wi-Fi

// Display (SPI). Its chip select is wired on, and its reset hangs on the port expander
#define PIN_LCD_SCLK 5
#define PIN_LCD_MOSI 1
#define PIN_LCD_DC 3
#define PIN_LCD_BL 6                // backlight, active high
#define LCD_SPI_HZ 40000000
#define LCD_FLIP 0                  // set to 1 if the picture is upside down with USB-C at the bottom

// One I2C bus for everything: touch, port expander, power chip, clock, motion sensor, sound chip, and
// the PN532 on the pin header
#define PIN_I2C_SDA 8
#define PIN_I2C_SCL 7
#define I2C_HZ 100000
#define TOUCH_ADDR 0x38
#define EXPANDER_ADDR 0x20          // TCA9554
#define EXPANDER_LCD_RST 1          // its pin 1 is the display's reset
#define NFC_ADDR 0x24

#define BACKLIGHT_FULL 100
#define BACKLIGHT_DIM 18
#define DIM_AFTER_MS (3UL * 60UL * 1000UL)   // idle screen dims after this long
