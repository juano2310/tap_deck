#include "board.h"

#include <Arduino.h>
#include <Wire.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <esp_lcd_io_spi.h>
#include <esp_lcd_panel_io.h>

#include "config.h"
#include "gfx.h"
#include "panel_init.h"
#include "ui.h"

namespace {

constexpr int W = gfx::W, H = gfx::H;
constexpr int BAND_ROWS = 24;
DMA_ATTR uint16_t band[W * BAND_ROWS];     // what the SPI hardware sends from
// The panel only takes windows whose left edge and width are multiples of 4 pixels, so the whole
// picture is kept in PSRAM and each change is sent widened to the next multiple.
uint16_t* frame = nullptr;
esp_lcd_panel_io_handle_t io = nullptr;
bool lcdOk = false;
bool touchOk = false;
SemaphoreHandle_t lcdLock, i2cLock;

bool passed(esp_err_t result, const char* step) {
  if (result == ESP_OK) return true;
  Serial.printf("[lcd] %s failed (%s)\n", step, esp_err_to_name(result));
  lcdOk = false;
  return false;
}

// On this bus a command travels inside a 32-bit word: 02 00 cmd 00, or 32 00 cmd 00 before pixels.
bool command(uint8_t c, const uint8_t* data = nullptr, size_t n = 0) {
  return passed(esp_lcd_panel_io_tx_param(io, (0x02 << 24) | (c << 8), data, n), "command");
}

bool beginLcd() {
  frame = (uint16_t*)heap_caps_calloc(W * H, sizeof(uint16_t), MALLOC_CAP_SPIRAM);
  if (!frame) { Serial.printf("[lcd] no PSRAM: build with PSRAM set to OPI\n"); return false; }

  spi_bus_config_t bus{};
  bus.sclk_io_num = PIN_LCD_SCLK;
  bus.data0_io_num = PIN_LCD_D0;
  bus.data1_io_num = PIN_LCD_D1;
  bus.data2_io_num = PIN_LCD_D2;
  bus.data3_io_num = PIN_LCD_D3;
  bus.data4_io_num = bus.data5_io_num = bus.data6_io_num = bus.data7_io_num = -1;
  bus.max_transfer_sz = sizeof(band);
  if (!passed(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), "SPI bus")) return false;

  esp_lcd_panel_io_spi_config_t cfg{};
  cfg.cs_gpio_num = (gpio_num_t)PIN_LCD_CS;
  cfg.dc_gpio_num = (gpio_num_t)-1;
  cfg.spi_mode = 0;
  cfg.pclk_hz = LCD_SPI_HZ;
  cfg.trans_queue_depth = 1;
  cfg.lcd_cmd_bits = 32;
  cfg.lcd_param_bits = 8;
  cfg.flags.quad_mode = true;
  if (!passed(esp_lcd_new_panel_io_spi(SPI2_HOST, &cfg, &io), "panel IO")) return false;

  if (!command(0x01)) return false;                // software reset
  delay(120);
  for (size_t i = 0; i < sizeof(PANEL_INIT);) {
    uint8_t c = PANEL_INIT[i], n = PANEL_INIT[i + 1];
    if (!command(c, n ? PANEL_INIT + i + 2 : nullptr, n)) return false;
    i += 2 + n;
  }
  const uint8_t colmod = 0x55, madctl = 0x00;      // 16 bits per pixel; RGB, portrait
  if (!command(0x11)) return false;                // sleep out
  delay(200);
  return command(0x21) && command(0x3A, &colmod, 1) && command(0x36, &madctl, 1) && command(0x29);
}

// Sends rows y0..y1-1, columns x0..x1-1 of the kept picture. Caller holds lcdLock.
void sendFrame(int x0, int y0, int x1, int y1) {
  x0 &= ~3;
  x1 = (x1 + 3) & ~3;
  int w = x1 - x0;
  while (y0 < y1) {
    int rows = min(BAND_ROWS, y1 - y0);
    uint16_t* out = band;
#if LCD_FLIP
    int px = W - x1, py = H - y0 - rows;
    for (int r = rows - 1; r >= 0; r--)
      for (int x = x1 - 1; x >= x0; x--) *out++ = __builtin_bswap16(frame[(y0 + r) * W + x]);
#else
    int px = x0, py = y0;
    for (int r = 0; r < rows; r++)                 // the panel wants the high byte first
      for (int x = x0; x < x1; x++) *out++ = __builtin_bswap16(frame[(y0 + r) * W + x]);
#endif
    int ex = px + w - 1, ey = py + rows - 1;
    uint8_t col[4] = {(uint8_t)(px >> 8), (uint8_t)px, (uint8_t)(ex >> 8), (uint8_t)ex};
    uint8_t row[4] = {(uint8_t)(py >> 8), (uint8_t)py, (uint8_t)(ey >> 8), (uint8_t)ey};
    // each command waits for the pixels queued before it, so band is free again by the next pass
    if (!command(0x2A, col, 4) || !command(0x2B, row, 4)) return;
    if (!passed(esp_lcd_panel_io_tx_color(io, (0x32 << 24) | (0x2C << 8), band, (size_t)w * rows * 2), "pixels")) return;
    if (!passed(esp_lcd_panel_io_tx_param(io, -1, nullptr, 0), "sync")) return;
    y0 += rows;
  }
}

// Caller holds lcdLock.
void rawPush(int x, int y, int w, int h, const uint16_t* px) {
  if (!lcdOk) return;
  int x0 = max(x, 0), y0 = max(y, 0), x1 = min(x + w, W), y1 = min(y + h, H);
  if (x0 >= x1 || y0 >= y1) return;
  for (int r = y0; r < y1; r++) memcpy(frame + r * W + x0, px + (r - y) * w + (x0 - x), (x1 - x0) * 2);
  sendFrame(x0, y0, x1, y1);
}

bool touchRead(uint16_t reg, uint8_t* out, uint8_t n) {
  board::I2cLock lock;
  Wire.beginTransmission(TOUCH_ADDR);
  Wire.write((uint8_t)(reg >> 8));
  Wire.write((uint8_t)reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint8_t)TOUCH_ADDR, n) != n) return false;
  for (uint8_t i = 0; i < n; i++) out[i] = Wire.read();
  return true;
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

I2cLock::I2cLock() { xSemaphoreTake(i2cLock, portMAX_DELAY); }
I2cLock::~I2cLock() { xSemaphoreGive(i2cLock); }

void begin() {
  lcdLock = xSemaphoreCreateMutex();
  i2cLock = xSemaphoreCreateMutex();
  // A restart in the middle of a transfer can leave the card reader holding the bus until its power is
  // taken off. So every restart waits for the end of the transfer, and no other one starts.
  esp_register_shutdown_handler([]() { xSemaphoreTake(i2cLock, pdMS_TO_TICKS(200)); });
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, LOW);
  pinMode(PIN_AMP_OFF, OUTPUT);
  digitalWrite(PIN_AMP_OFF, HIGH);
  rgbLedWrite(PIN_WS2812, 0, 0, 0);

  lcdOk = beginLcd();
  gfx::fillRect(0, 0, W, H, gfx::BG);
  ledcAttach(PIN_LCD_BL, 20000, 8);
  backlight(BACKLIGHT_PERCENT);
  Serial.printf("[lcd] %s\n", lcdOk ? "ready" : "not working");

  // touch: held in reset at power-up, and it keeps the I2C bus busy until it is let go
  pinMode(PIN_TOUCH_RST, OUTPUT);
  digitalWrite(PIN_TOUCH_RST, LOW);
  delay(100);
  digitalWrite(PIN_TOUCH_RST, HIGH);
  delay(100);
  bool bus = Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_HZ);
  if (bus) Wire.setTimeOut(60);
  uint32_t start = millis();
  while (bus && !touchOk && millis() - start < 1000) {
    uint8_t status = 0xFF;
    touchOk = touchRead(0x0001, &status, 1) && (status & 0x0F) == 0;
    if (!touchOk) delay(10);
  }
  Serial.printf("[touch] %s\n", touchOk ? "ready" : "not found");
}

void backlight(int percent) {
  percent = constrain(percent, 0, 100);
  ledcWrite(PIN_LCD_BL, (uint32_t)(percent * 255 / 100));
}

bool touch(int& x, int& y) {
  static bool down = false;
  static int lastX = 0, lastY = 0;
  static uint32_t lastPoll = 0, lastNews = 0;
  if (!touchOk) return false;
  uint32_t now = millis();
  if (now - lastPoll >= 15) {
    lastPoll = now;
    uint8_t info = 0, p[4];
    if (touchRead(0x0010, &info, 1) && (info & 0x08) && touchRead(0x0014, p, 4)) {   // bit 3: new data
      lastNews = now;
      down = p[0] & 0x80;
      if (down) {
        lastX = ((p[0] & 0x3F) << 8) | p[1];
        lastY = ((p[2] & 0x3F) << 8) | p[3];
#if LCD_FLIP
        lastX = W - 1 - lastX;
        lastY = H - 1 - lastY;
#endif
      }
    } else if (down && now - lastNews > 1500) {
      down = false;                                // no word from the chip: do not leave a key held
    }
  }
  x = lastX;
  y = lastY;
  return down && x >= 0 && y >= 0 && x < W && y < H;
}

bool pushArt(int epoch, int x, int y, int w, int h, const uint16_t* px) {
  bool ok = false;
  xSemaphoreTake(lcdLock, portMAX_DELAY);
  if (ui::artEpoch() == epoch) { rawPush(x, y, w, h, px); ok = true; }
  xSemaphoreGive(lcdLock);
  return ok;
}

}  // namespace board
