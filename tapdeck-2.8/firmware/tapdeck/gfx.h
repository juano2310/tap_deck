// Small drawing layer: flat fills, 1 px rules and anti-aliased text, drawn into a
// strip of RAM and pushed to the LCD. No frame buffer, so it fits an ESP32 without PSRAM.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>

namespace gfx {

constexpr int W = 240, H = 320;
constexpr bool ROOMY = false;       // no extra memory: covers are kept in the flash, at a quarter of their size
typedef uint16_t Color;  // RGB565

constexpr Color rgb(uint8_t r, uint8_t g, uint8_t b) {
  return (Color)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Fox One colours, adjusted for this panel. Its backlight shows through dark areas as a blue
// glow, so the ground is pure black and the greys and rules are lighter than in the app.
constexpr Color BG = rgb(0, 0, 0);
constexpr Color SURFACE = rgb(0x30, 0x30, 0x2D);
constexpr Color LINE = rgb(0x62, 0x61, 0x5C);
constexpr Color FAINT = rgb(0xA6, 0xA5, 0x9E);
constexpr Color MUTED = rgb(0xC8, 0xC7, 0xC0);
constexpr Color TEXT = rgb(0xFF, 0xFF, 0xFF);
constexpr Color OK = rgb(0x57, 0xA6, 0xFF);
constexpr Color ALERT = rgb(0xFF, 0x6A, 0x3D);

struct Glyph {
  uint32_t off;   // into the font's bitmap, 4 bits per pixel, rows padded to a byte
  uint16_t cp;    // Unicode code point
  uint16_t adv;   // advance, 1/64 px
  uint8_t w, h;
  int8_t xo, yo;  // left bearing, top above the baseline
};

// How much closer two letters stand than their widths say, "To" for example.
struct Kern {
  uint16_t a, b;  // code points
  int8_t by;      // 1/512 of the font's size
};

struct Font {
  const Glyph* glyphs;
  const uint8_t* bmp;
  uint16_t count;
  uint8_t px;
  int8_t ascent, descent;
  const Kern* kerns = nullptr;      // sorted by a, then b. The fonts of this version have none
  uint16_t kernCount = 0;
};

extern const Font fontDisplay;   // Inter Medium 38: the one headline of a screen
extern const Font fontTitle;     // Inter Bold 17: track title
extern const Font fontMeta;      // Inter Medium 14: artist and album under it
extern const Font fontRow;       // Inter Medium 24: list rows
extern const Font fontBody;      // Inter Medium 18: sentences, artist
extern const Font fontWordmark;  // Inter Bold 16
extern const Font fontLabel;     // JetBrains Mono Bold 14: uppercase legends
extern const Font fontMono;      // JetBrains Mono Medium 18: data
extern const Font fontSmall;     // JetBrains Mono Medium 12: the network address, and the version under the menu
extern const Font fontArrow;     // Inter Medium 32: the < > and arrow glyphs
extern const Font fontIcon;      // our icons, 96 square: from assets/icons/icons.py, their middle on the baseline

// Implemented by the display driver (lcd.cpp on the board, the host harness in tests).
// Pixels are RGB565 in native byte order.
void lcdPush(int x, int y, int w, int h, const uint16_t* pixels);

int textWidth(const Font& f, const char* utf8, int tracking = 0);
std::string upper(const char* utf8);

// One strip is alive at a time and only the UI task uses it.
class Strip {
 public:
  static constexpr int MAX_PIXELS = W * 60;
  static constexpr int BAND_PIXELS = W * 16;  // how much of it is in memory at a time: the memory saved is what the network lives on
  static constexpr int MAX_OPS = 14;                 // things drawn into one strip
  Strip(int x, int y, int w, int h, Color bg);
  void fill(int x, int y, int w, int h, Color c);          // screen coordinates
  void rule(int y, Color c = LINE) { fill(x0_, y, w_, 1, c); }
  // Draws one line of text; returns the x after the last glyph. If maxWidth > 0 the
  // text is cut with an ellipsis.
  int text(const Font& f, int x, int baseline, const char* utf8, Color c, int maxWidth = 0, int tracking = 0);
  void dot(int cx, int cy, int diameter, Color c);
  void push();

 private:
  void drawFill(int x, int y, int w, int h, Color c);
  int drawText(const Font& f, int x, int baseline, const char* utf8, Color c, int maxWidth, int tracking);
  void drawDot(int cx, int cy, int diameter, Color c);
  int x0_, y0_, w_, h_;
  int bandY_ = 0, bandH_ = 0;   // the part that is in memory now
  int count_ = 0;
  Color bg_ = BG;
};

// Fills a region with one colour, in strips.
void fillRect(int x, int y, int w, int h, Color c);

}  // namespace gfx
