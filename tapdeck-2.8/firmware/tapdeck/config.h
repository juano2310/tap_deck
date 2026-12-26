// Tap Deck - board pins and build settings
// Board: NiceMCU-32S-DEV_2.8IPS (ESP32-D0WD-V3, ST7789 240x320, CST816D touch)
// Pin numbers are from the maker's BoardConfig.h and schematic V2.0.
#pragma once

#include "version.h"
#define BOARD_ID "2.8"                // which firmware file fits this board
#define DEVICE_NAME "Tap Deck"
#define HOSTNAME "tapdeck"          // http://tapdeck.local
#define FIRMWARE_FEED "https://juano2310.github.io/tap_deck/firmware/"   // where releases are published
#define AP_NAME "TapDeck-Setup"     // network the device opens when it has no Wi-Fi

// Display (SPI)
#define PIN_LCD_MOSI 13
#define PIN_LCD_SCLK 14
#define PIN_LCD_CS 15
#define PIN_LCD_DC 12
#define PIN_LCD_PULSE 2             // start-up pulse the maker's firmware sends
#define PIN_LCD_BL 25               // backlight, active high
#define LCD_SPI_HZ 24000000
#define LCD_BGR 0                   // set to 1 if red and blue come out swapped

// Touch (I2C bus 0, on the board)
#define PIN_TOUCH_SDA 33
#define PIN_TOUCH_SCL 32
#define PIN_TOUCH_INT 36
#define TOUCH_ADDR 0x15

// PN532 NFC reader (I2C bus 1, the board's "I2C" connector: 3V3, IO21, IO22, GND)
#define PIN_NFC_SDA 21
#define PIN_NFC_SCL 22
#define NFC_ADDR 0x24

// RGB LED on the back of the board, active low. Kept off.
#define PIN_LED_R 4
#define PIN_LED_G 16
#define PIN_LED_B 17

#define BACKLIGHT_FULL 100
#define BACKLIGHT_DIM 18
#define DIM_AFTER_MS (3UL * 60UL * 1000UL)   // idle screen dims after this long
