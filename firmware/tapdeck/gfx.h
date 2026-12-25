// Small drawing layer: flat fills, 1 px rules and anti-aliased text, drawn into a
// strip of RAM and pushed to the LCD. No frame buffer, so it fits an ESP32 without PSRAM.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>

namespace gfx {

constexpr int W = 240, H = 320;
typedef uint16_t Color;  // RGB565

constexpr Color rgb(uint8_t r, uint8_t g, uint8_t b) {
  return (Color)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Fox One colour tokens
constexpr Color BG = rgb(0x0A, 0x0A, 0x09);
constexpr Color SURFACE = rgb(0x14, 0x14, 0x13);
constexpr Color LINE = rgb(0x2A, 0x2A, 0x27);
constexpr Color FAINT = rgb(0x7D, 0x7C, 0x75);
constexpr Color MUTED = rgb(0x8E, 0x8D, 0x86);
constexpr Color TEXT = rgb(0xF2, 0xF1, 0xEC);
constexpr Color OK = rgb(0x57, 0xA6, 0xFF);
constexpr Color ALERT = rgb(0xFF, 0x6A, 0x3D);

struct Glyph {
  uint32_t off;   // into the font's bitmap, 4 bits per pixel, rows padded to a byte
  uint16_t cp;    // Unicode code point
  uint16_t adv;   // advance, 1/64 px
  uint8_t w, h;
  int8_t xo, yo;  // left bearing, top above the baseline
};

struct Font {
  const Glyph* glyphs;
  const uint8_t* bmp;
  uint16_t count;
  uint8_t px;
  int8_t ascent, descent;
};

extern const Font fontDisplay;   // Inter Medium 34: the one headline of a screen
extern const Font fontTitle;     // Inter Medium 17: track title
extern const Font fontRow;       // Inter Regular 18: list rows
extern const Font fontBody;      // Inter Regular 13: sentences, artist
extern const Font fontWordmark;  // Inter Bold 12
extern const Font fontLabel;     // JetBrains Mono Medium 10: uppercase legends
extern const Font fontMono;      // JetBrains Mono Regular 12: data
extern const Font fontArrow;     // Inter Regular 26: the < > and arrow glyphs

// Implemented by the display driver (lcd.cpp on the board, the host harness in tests).
// Pixels are RGB565 in native byte order.
void lcdPush(int x, int y, int w, int h, const uint16_t* pixels);

int textWidth(const Font& f, const char* utf8, int tracking = 0);
std::string upper(const char* utf8);

// One strip is alive at a time and only the UI task uses it.
class Strip {
 public:
  static constexpr int MAX_PIXELS = W * 48;
  Strip(int x, int y, int w, int h, Color bg);
  void fill(int x, int y, int w, int h, Color c);          // screen coordinates
  void rule(int y, Color c = LINE) { fill(x0_, y, w_, 1, c); }
  // Draws one line of text; returns the x after the last glyph. If maxWidth > 0 the
  // text is cut with an ellipsis.
  int text(const Font& f, int x, int baseline, const char* utf8, Color c, int maxWidth = 0, int tracking = 0);
  void dot(int cx, int cy, int diameter, Color c);
  void push();

 private:
  int x0_, y0_, w_, h_;
};

// Fills a region with one colour, in strips.
void fillRect(int x, int y, int w, int h, Color c);

}  // namespace gfx
