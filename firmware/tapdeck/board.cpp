#include "board.h"

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>

#include "config.h"
#include "gfx.h"
#include "ui.h"

namespace {

SPIClass spi(HSPI);
SemaphoreHandle_t lcdLock;
bool touchOk = false;

void command(uint8_t c, const uint8_t* data = nullptr, size_t n = 0) {
  digitalWrite(PIN_LCD_DC, LOW);
  spi.transfer(c);
  digitalWrite(PIN_LCD_DC, HIGH);
  if (n) spi.writeBytes(data, n);
}

// Caller holds lcdLock.
void rawPush(int x, int y, int w, int h, const uint16_t* px) {
  if (w <= 0 || h <= 0) return;
  uint8_t col[4] = {(uint8_t)(x >> 8), (uint8_t)x, (uint8_t)((x + w - 1) >> 8), (uint8_t)(x + w - 1)};
  uint8_t row[4] = {(uint8_t)(y >> 8), (uint8_t)y, (uint8_t)((y + h - 1) >> 8), (uint8_t)(y + h - 1)};
  spi.beginTransaction(SPISettings(LCD_SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_LCD_CS, LOW);
  command(0x2A, col, 4);
  command(0x2B, row, 4);
  command(0x2C);
  uint8_t buf[512];
  size_t total = (size_t)w * h, done = 0;
  while (done < total) {
    size_t n = total - done;
    if (n > sizeof(buf) / 2) n = sizeof(buf) / 2;
    for (size_t i = 0; i < n; i++) {         // the panel wants the high byte first
      uint16_t c = px[done + i];
      buf[2 * i] = (uint8_t)(c >> 8);
      buf[2 * i + 1] = (uint8_t)c;
    }
    spi.writeBytes(buf, n * 2);
    done += n;
  }
  digitalWrite(PIN_LCD_CS, HIGH);
  spi.endTransaction();
}

}  // namespace

namespace gfx {
void lcdPush(int x, int y, int w, int h, const uint16_t* px) {
  xSemaphoreTake(lcdLock, portMAX_DELAY);
  rawPush(x, y, w, h, px);
  xSemaphoreGive(lcdLock);
}
}  // namespace gfx

namespace board {

void begin() {
  lcdLock = xSemaphoreCreateMutex();
  for (int pin : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) { pinMode(pin, OUTPUT); digitalWrite(pin, HIGH); }
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, LOW);
  pinMode(PIN_LCD_CS, OUTPUT); digitalWrite(PIN_LCD_CS, HIGH);
  pinMode(PIN_LCD_DC, OUTPUT); digitalWrite(PIN_LCD_DC, HIGH);
  pinMode(PIN_LCD_PULSE, OUTPUT);
  digitalWrite(PIN_LCD_PULSE, LOW); delay(20);
  digitalWrite(PIN_LCD_PULSE, HIGH); delay(80);

  spi.begin(PIN_LCD_SCLK, -1, PIN_LCD_MOSI, -1);
  spi.beginTransaction(SPISettings(LCD_SPI_HZ, MSBFIRST, SPI_MODE0));
  digitalWrite(PIN_LCD_CS, LOW);
  command(0x01); delay(150);                       // software reset
  command(0x11); delay(120);                       // sleep out
  const uint8_t madctl = LCD_BGR ? 0x08 : 0x00;    // portrait, USB-C at the bottom
  command(0x36, &madctl, 1);
  const uint8_t colmod = 0x55;                     // 16 bits per pixel
  command(0x3A, &colmod, 1);
  command(0x21);                                   // inversion on, as this IPS panel needs
  command(0x13);                                   // normal display mode
  command(0x29); delay(20);                        // display on
  digitalWrite(PIN_LCD_CS, HIGH);
  spi.endTransaction();

  gfx::fillRect(0, 0, gfx::W, gfx::H, gfx::BG);
  ledcAttach(PIN_LCD_BL, 5000, 8);
  backlight(BACKLIGHT_FULL);

  pinMode(PIN_TOUCH_INT, INPUT);
  touchOk = Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL, 400000);
  if (touchOk) Wire.setTimeOut(12);
}

void backlight(int percent) {
  if (percent < 0) percent = 0;
  if (percent > 100) percent = 100;
  ledcWrite(PIN_LCD_BL, (uint32_t)(percent * 255 / 100));
}

bool touch(int& x, int& y) {
  if (!touchOk) return false;
  uint8_t raw[5];
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write(0x02);                                // finger count, then 12-bit X and Y
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)TOUCH_ADDR, (uint8_t)sizeof(raw)) != sizeof(raw)) return false;
  for (auto& v : raw) v = Wire.read();
  if ((raw[0] & 0x0F) != 1) return false;
  x = ((raw[1] & 15) << 8) | raw[2];
  y = ((raw[3] & 15) << 8) | raw[4];
  return x < gfx::W && y < gfx::H;
}

bool pushArt(int epoch, int x, int y, int w, int h, const uint16_t* px) {
  bool ok = false;
  xSemaphoreTake(lcdLock, portMAX_DELAY);
  if (ui::artEpoch() == epoch) { rawPush(x, y, w, h, px); ok = true; }
  xSemaphoreGive(lcdLock);
  return ok;
}

}  // namespace board
