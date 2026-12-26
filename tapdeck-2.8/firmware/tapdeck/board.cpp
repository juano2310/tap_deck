#include "board.h"

#include <Arduino.h>
#include <Wire.h>
#include <driver/spi_master.h>
#include <esp_lcd_io_spi.h>
#include <esp_lcd_panel_io.h>
#include <esp_lcd_panel_ops.h>
#include <esp_lcd_panel_st7789.h>

#include "config.h"
#include "gfx.h"
#include "ui.h"

namespace {

// The panel is driven through ESP-IDF's ST7789 driver on SPI3, as the maker's firmware does.
// Driving it with Arduino's SPIClass on HSPI left the real panel blank.
constexpr int PUSH_PIXELS = gfx::W * 16;
DMA_ATTR uint16_t pushBuf[PUSH_PIXELS];
esp_lcd_panel_io_handle_t io = nullptr;
esp_lcd_panel_handle_t lcd = nullptr;
bool lcdOk = false;
SemaphoreHandle_t lcdLock;
bool touchOk = false;

bool passed(esp_err_t result, const char* step) {
  if (result == ESP_OK) return true;
  Serial.printf("[lcd] %s failed (%s)\n", step, esp_err_to_name(result));
  lcdOk = false;
  return false;
}

bool beginLcd() {
  spi_bus_config_t bus{};
  bus.mosi_io_num = PIN_LCD_MOSI;
  bus.miso_io_num = -1;
  bus.sclk_io_num = PIN_LCD_SCLK;
  bus.quadwp_io_num = bus.quadhd_io_num = -1;
  bus.max_transfer_sz = sizeof(pushBuf);
  if (!passed(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO), "SPI bus")) return false;

  esp_lcd_panel_io_spi_config_t cfg{};
  cfg.cs_gpio_num = (gpio_num_t)PIN_LCD_CS;
  cfg.dc_gpio_num = (gpio_num_t)PIN_LCD_DC;
  cfg.spi_mode = 0;
  cfg.pclk_hz = LCD_SPI_HZ;
  cfg.trans_queue_depth = 1;
  cfg.lcd_cmd_bits = 8;
  cfg.lcd_param_bits = 8;
  if (!passed(esp_lcd_new_panel_io_spi(SPI3_HOST, &cfg, &io), "panel IO")) return false;

  esp_lcd_panel_dev_config_t panel{};
  panel.reset_gpio_num = (gpio_num_t)-1;           // the panel's reset is wired to the ESP32's EN pin
  panel.rgb_ele_order = LCD_BGR ? LCD_RGB_ELEMENT_ORDER_BGR : LCD_RGB_ELEMENT_ORDER_RGB;
  panel.bits_per_pixel = 16;
  if (!passed(esp_lcd_new_panel_st7789(io, &panel, &lcd), "ST7789")) return false;
  if (!passed(esp_lcd_panel_reset(lcd), "reset")) return false;
  if (!passed(esp_lcd_panel_init(lcd), "init")) return false;
  if (!passed(esp_lcd_panel_invert_color(lcd, true), "invert")) return false;   // this IPS panel needs it
  if (!passed(esp_lcd_panel_disp_on_off(lcd, true), "display on")) return false;
  delay(20);
  return true;
}

// Caller holds lcdLock.
void rawPush(int x, int y, int w, int h, const uint16_t* px) {
  if (!lcdOk || w <= 0 || h <= 0 || w > PUSH_PIXELS) return;
  while (h > 0) {
    int rows = PUSH_PIXELS / w;
    if (rows > h) rows = h;
    int n = rows * w;
    for (int i = 0; i < n; i++) pushBuf[i] = __builtin_bswap16(px[i]);   // the panel wants the high byte first
    if (!passed(esp_lcd_panel_draw_bitmap(lcd, x, y, x + w, y + rows, pushBuf), "draw")) return;
    // An empty transfer waits for the queued DMA write, so pushBuf can be used again.
    if (!passed(esp_lcd_panel_io_tx_param(io, -1, nullptr, 0), "sync")) return;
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

void begin() {
  lcdLock = xSemaphoreCreateMutex();
  for (int pin : {PIN_LED_R, PIN_LED_G, PIN_LED_B}) { pinMode(pin, OUTPUT); digitalWrite(pin, HIGH); }
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, LOW);
  pinMode(PIN_LCD_PULSE, OUTPUT);
  digitalWrite(PIN_LCD_PULSE, LOW); delay(20);
  digitalWrite(PIN_LCD_PULSE, HIGH); delay(80);

  lcdOk = beginLcd();
  gfx::fillRect(0, 0, gfx::W, gfx::H, gfx::BG);
  ledcAttach(PIN_LCD_BL, 400, 8);
  backlight(BACKLIGHT_PERCENT);
  Serial.printf("[lcd] %s\n", lcdOk ? "ready" : "not working");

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
