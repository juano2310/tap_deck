#include "board.h"

#include <Arduino.h>
#include <Wire.h>
#include <driver/spi_master.h>
#include <esp_lcd_io_spi.h>
#include <esp_lcd_panel_io.h>

#include "config.h"
#include "gfx.h"
#include "ui.h"

namespace {

constexpr int W = gfx::W, H = gfx::H;
constexpr int BAND_ROWS = 24;
DMA_ATTR uint16_t band[W * BAND_ROWS];     // what the SPI hardware sends from
esp_lcd_panel_io_handle_t io = nullptr;
bool lcdOk = false;
bool touchOk = false;
SemaphoreHandle_t lcdLock, i2cLock;

// Waveshare's start-up values. Each row: command, number of values, values.
const uint8_t PANEL_INIT[] = {
    0x3A, 1, 0x55,                                 // 16 bits per pixel
    0xF0, 1, 0xC3,
    0xF0, 1, 0x96,
    0xB4, 1, 0x01,
    0xB6, 3, 0x80, 0x22, 0x3B,
    0xE8, 8, 0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33,
    0xC1, 1, 0x06,
    0xC2, 1, 0xA7,
    0xC5, 1, 0x18,
    0xE0, 14, 0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B,
    0xE1, 14, 0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B,
    0xF0, 1, 0x3C,
    0xF0, 1, 0x69,
};

bool passed(esp_err_t result, const char* step) {
  if (result == ESP_OK) return true;
  Serial.printf("[lcd] %s failed (%s)\n", step, esp_err_to_name(result));
  lcdOk = false;
  return false;
}

bool command(uint8_t c, const uint8_t* data = nullptr, size_t n = 0) {
  return passed(esp_lcd_panel_io_tx_param(io, c, data, n), "command");
}

// A restart can hit a chip in the middle of an answer. The chips keep their power, so it goes on
// holding the data line and nothing on the bus can be reached, not even after another restart. It lets
// go when it gets the clock for the rest of its answer. The clock line can be held too (the card reader
// does it): then only taking the power off helps. Returns the clocks it took, 0 when the bus was free,
// -1 when it stays blocked.
int freeBus(int& sda, int& scl) {
  pinMode(PIN_I2C_SDA, INPUT_PULLUP);
  pinMode(PIN_I2C_SCL, INPUT_PULLUP);
  delay(2);
  sda = digitalRead(PIN_I2C_SDA);
  scl = digitalRead(PIN_I2C_SCL);
  if (sda && scl) return 0;
  for (int i = 0; i < 50 && !digitalRead(PIN_I2C_SCL); i++) delay(2);    // a chip may hold the clock for a while
  digitalWrite(PIN_I2C_SCL, HIGH);
  pinMode(PIN_I2C_SCL, OUTPUT_OPEN_DRAIN);
  int clocks = 0;
  while (clocks < 600 && !digitalRead(PIN_I2C_SDA)) {
    digitalWrite(PIN_I2C_SCL, LOW);
    delayMicroseconds(5);
    digitalWrite(PIN_I2C_SCL, HIGH);
    delayMicroseconds(5);
    clocks++;
  }
  digitalWrite(PIN_I2C_SDA, LOW);                              // a stop: whoever still listens starts over
  pinMode(PIN_I2C_SDA, OUTPUT_OPEN_DRAIN);
  delayMicroseconds(5);
  digitalWrite(PIN_I2C_SDA, HIGH);
  delayMicroseconds(5);
  bool ok = digitalRead(PIN_I2C_SDA) && digitalRead(PIN_I2C_SCL);
  pinMode(PIN_I2C_SDA, INPUT_PULLUP);
  pinMode(PIN_I2C_SCL, INPUT_PULLUP);
  return ok ? clocks : -1;
}

bool i2cWrite(uint8_t addr, uint8_t reg, uint8_t value) {
  board::I2cLock lock;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

int i2cRead(uint8_t addr, uint8_t reg, uint8_t* out, uint8_t n) {
  board::I2cLock lock;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom(addr, n) != n) return 0;
  for (uint8_t i = 0; i < n; i++) out[i] = Wire.read();
  return n;
}

// The display's reset is a pin of the port expander. The other pins are left as they are.
bool resetLcd() {
  const uint8_t bit = 1 << EXPANDER_LCD_RST;
  uint8_t level, dir;
  if (!i2cRead(EXPANDER_ADDR, 0x01, &level, 1) || !i2cRead(EXPANDER_ADDR, 0x03, &dir, 1)) return false;
  if (!i2cWrite(EXPANDER_ADDR, 0x01, level | bit) || !i2cWrite(EXPANDER_ADDR, 0x03, dir & ~bit)) return false;
  delay(10);
  i2cWrite(EXPANDER_ADDR, 0x01, level & ~bit);
  delay(20);
  bool ok = i2cWrite(EXPANDER_ADDR, 0x01, level | bit);
  delay(200);
  return ok;
}

bool beginLcd() {
  spi_bus_config_t bus{};
  bus.mosi_io_num = PIN_LCD_MOSI;
  bus.miso_io_num = -1;
  bus.sclk_io_num = PIN_LCD_SCLK;
  bus.quadwp_io_num = bus.quadhd_io_num = -1;
  bus.max_transfer_sz = sizeof(band);
  if (!passed(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), "SPI bus")) return false;

  esp_lcd_panel_io_spi_config_t cfg{};
  cfg.cs_gpio_num = (gpio_num_t)-1;
  cfg.dc_gpio_num = (gpio_num_t)PIN_LCD_DC;
  cfg.spi_mode = 0;
  cfg.pclk_hz = LCD_SPI_HZ;
  cfg.trans_queue_depth = 1;
  cfg.lcd_cmd_bits = 8;
  cfg.lcd_param_bits = 8;
  if (!passed(esp_lcd_new_panel_io_spi(SPI2_HOST, &cfg, &io), "panel IO")) return false;

  // after the SPI pins are set up: with no chip select, a stray clock edge would shift every later bit
  if (!resetLcd()) { Serial.printf("[lcd] port expander not found, no reset\n"); return false; }
  for (size_t i = 0; i < sizeof(PANEL_INIT);) {
    uint8_t c = PANEL_INIT[i], n = PANEL_INIT[i + 1];
    if (!command(c, PANEL_INIT + i + 2, n)) return false;
    i += 2 + n;
  }
  if (!command(0x11)) return false;                // sleep out
  delay(120);
  const uint8_t madctl = LCD_FLIP ? 0xC8 : 0x08;   // portrait, blue first
  return command(0x38) && command(0x36, &madctl, 1) && command(0x21) && command(0x29);
}

// Caller holds lcdLock.
void rawPush(int x, int y, int w, int h, const uint16_t* px) {
  if (!lcdOk || x < 0 || y < 0 || w <= 0 || h <= 0 || x + w > W || y + h > H) return;
  const int perPass = (W * BAND_ROWS) / w;
  while (h > 0) {
    int rows = min(perPass, h), n = rows * w, ex = x + w - 1, ey = y + rows - 1;
    for (int i = 0; i < n; i++) band[i] = __builtin_bswap16(px[i]);     // the panel wants the high byte first
    uint8_t col[4] = {(uint8_t)(x >> 8), (uint8_t)x, (uint8_t)(ex >> 8), (uint8_t)ex};
    uint8_t row[4] = {(uint8_t)(y >> 8), (uint8_t)y, (uint8_t)(ey >> 8), (uint8_t)ey};
    if (!command(0x2A, col, 4) || !command(0x2B, row, 4)) return;
    if (!passed(esp_lcd_panel_io_tx_color(io, 0x2C, band, n * 2), "pixels")) return;
    if (!passed(esp_lcd_panel_io_tx_param(io, -1, nullptr, 0), "sync")) return;     // wait: band is used again
    px += n;
    y += rows;
    h -= rows;
  }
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
  int sda, scl, clocks = freeBus(sda, scl);
  bool bus = Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, I2C_HZ);     // first: the display's reset needs it
  if (bus) Wire.setTimeOut(60);

  lcdOk = bus && beginLcd();
  gfx::fillRect(0, 0, W, H, gfx::BG);
  ledcAttach(PIN_LCD_BL, 20000, 8);
  backlight(BACKLIGHT_PERCENT);
  Serial.printf("[lcd] %s\n", lcdOk ? "ready" : "not working");

  uint8_t fingers;
  for (int i = 0; bus && !touchOk && i < 20; i++) {
    touchOk = i2cRead(TOUCH_ADDR, 0x02, &fingers, 1);
    if (!touchOk) delay(20);
  }
  if (clocks > 0) Serial.printf("[i2c] a chip held the data line, free after %d clocks\n", clocks);
  if (clocks < 0) Serial.printf("[i2c] a chip holds the %s line: take the power off for a moment\n", scl ? "data" : "clock");
  Serial.printf("[touch] %s\n", touchOk ? "ready" : "not found");
}

void backlight(int percent) {
  percent = constrain(percent, 0, 100);
  ledcWrite(PIN_LCD_BL, (uint32_t)(percent * 255 / 100));
}

bool touch(int& x, int& y) {
  static bool down = false;
  static int lastX = 0, lastY = 0;
  static uint32_t lastPoll = 0;
  if (!touchOk) return false;
  uint32_t now = millis();
  if (now - lastPoll >= 15) {
    lastPoll = now;
    uint8_t d[5];                                  // finger count, then 12-bit X and Y
    down = i2cRead(TOUCH_ADDR, 0x02, d, 5) && (d[0] & 0x0F) >= 1 && (d[0] & 0x0F) <= 2;
    if (down) {
      lastX = ((d[1] & 0x0F) << 8) | d[2];
      lastY = ((d[3] & 0x0F) << 8) | d[4];
#if LCD_FLIP
      lastX = W - 1 - lastX;
      lastY = H - 1 - lastY;
#endif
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
