// Small drawing layer: flat fills, 1 px rules and anti-aliased text, drawn into a
// strip of RAM and pushed to the LCD. No frame buffer, and board.cpp keeps the picture in PSRAM.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>

namespace gfx {

constexpr int W = 320, H = 480;
constexpr bool ROOMY = true;        // megabytes of extra memory: covers are kept as they are, and scaled in a finer way
typedef uint16_t Color;  // RGB565

constexpr Color rgb(uint8_t r, uint8_t g, uint8_t b) {
  return (Color)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Fox One colours, adjusted for this panel. Its backlight shows through dark areas as a blue
// glow, so the ground is pure black and the greys are lighter than in the app.
constexpr Color BG = rgb(0, 0, 0);
constexpr Color SURFACE = rgb(0x28, 0x28, 0x20);           // the picture area without a picture, and what is under a finger
constexpr Color LINE = rgb(0x48, 0x48, 0x40);
constexpr Color MUTED = rgb(0xB0, 0xB0, 0xA8);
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
  const Kern* kerns = nullptr;      // sorted by a, then b
  uint16_t kernCount = 0;
};

// Four sizes of text and one for large numbers: tools/mkfonts.py bakes them.
extern const Font fontNumber;    // Inter Medium 60: a pairing code, a percentage, the volume. Digits only
extern const Font fontHead;      // Inter Medium 24: what a screen says
extern const Font fontTitle;     // Inter Medium 21: the song, the names in a list
extern const Font fontBody;      // Inter Medium 16: everything under those
extern const Font fontLabel;     // JetBrains Mono Bold 13: uppercase legends, addresses
extern const Font fontData;      // JetBrains Mono Medium 17: what is to be typed somewhere
extern const Font fontIcon;      // drawings 128 square in a cover's place, their middle on the baseline
extern const Font fontKey;       // the same 28 square: play, next, a tick and so on

// Implemented by the display driver (lcd.cpp on the board, the host harness in tests).
// Pixels are RGB565 in native byte order.
void lcdPush(int x, int y, int w, int h, const uint16_t* pixels);

int textWidth(const Font& f, const char* utf8, int tracking = 0);
std::string upper(const char* utf8);

// One strip is alive at a time and only the UI task uses it.
class Strip {
 public:
  static constexpr int MAX_PIXELS = W * 100;
  static constexpr int BAND_PIXELS = MAX_PIXELS;  // all of it is in memory at once: there is room
  static constexpr int MAX_OPS = 24;                 // things drawn into one strip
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
