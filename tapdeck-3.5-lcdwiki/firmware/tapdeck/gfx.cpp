#include "gfx.h"

#include <string.h>

namespace gfx {

// Only a band of the strip is in memory at a time. The strip notes what is to be drawn, and push()
// draws it once per band, with what falls outside the band left out.
static uint16_t g_buf[Strip::BAND_PIXELS];

struct Op {
  enum Kind : uint8_t { FILL, TEXT, DOT } kind;
  Color color;
  int16_t x, y, w, h;          // TEXT: y is the baseline, w the most width. DOT: w is the diameter
  int8_t tracking;
  const Font* font;
  std::string text;
};
static Op g_ops[Strip::MAX_OPS];

static const Glyph* findGlyph(const Font& f, uint32_t cp) {
  int lo = 0, hi = (int)f.count - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    uint16_t c = f.glyphs[mid].cp;
    if (c == cp) return &f.glyphs[mid];
    if (c < cp) lo = mid + 1; else hi = mid - 1;
  }
  return nullptr;
}

// Reads one UTF-8 code point and advances p. Bad bytes come back as '?'.
static uint32_t nextCp(const char*& p) {
  uint8_t c = (uint8_t)*p++;
  if (c < 0x80) return c;
  int extra = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : (c >= 0xC0) ? 1 : -1;
  if (extra < 0) return '?';
  uint32_t cp = c & (0x3F >> extra);
  while (extra-- > 0) {
    uint8_t n = (uint8_t)*p;
    if ((n & 0xC0) != 0x80) return '?';
    cp = (cp << 6) | (n & 0x3F);
    p++;
  }
  return cp;
}

static const Glyph* glyphFor(const Font& f, uint32_t cp) {
  const Glyph* g = findGlyph(f, cp);
  if (g) return g;
  if (cp == 0x2019 || cp == 0x2018) g = findGlyph(f, '\'');
  if (!g && (cp == 0x201C || cp == 0x201D)) g = findGlyph(f, '"');
  if (!g && cp == 0xA0) g = findGlyph(f, ' ');
  if (!g) g = findGlyph(f, '?');
  return g;
}

// What goes between two glyphs besides their widths, in 1/64 px. 0 in a font without such pairs.
static int kern64(const Font& f, const Glyph* a, const Glyph* b) {
  if (!f.kernCount || !a) return 0;
  const uint32_t want = (uint32_t)a->cp << 16 | b->cp;
  int lo = 0, hi = (int)f.kernCount - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    const Kern& k = f.kerns[mid];
    uint32_t at = (uint32_t)k.a << 16 | k.b;
    if (at == want) return k.by * f.px / 8;
    if (at < want) lo = mid + 1; else hi = mid - 1;
  }
  return 0;
}

int textWidth(const Font& f, const char* s, int tracking) {
  int x64 = 0;
  const Glyph* last = nullptr;
  while (*s) {
    const Glyph* g = glyphFor(f, nextCp(s));
    if (!g) continue;
    x64 += kern64(f, last, g) + g->adv + tracking * 64;
    last = g;
  }
  return (x64 + 63) / 64;
}

static void appendCp(std::string& o, uint32_t cp) {
  if (cp < 0x80) o += (char)cp;
  else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
  else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 0x3F)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
}

std::string upper(const char* s) {
  std::string o;
  while (*s) {
    uint32_t cp = nextCp(s);
    if (cp >= 'a' && cp <= 'z') cp -= 32;
    else if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) cp -= 32;
    else if (cp == 0xFF) cp = 0x178;
    else if ((cp >= 0x100 && cp <= 0x137) || (cp >= 0x14A && cp <= 0x177)) { if (cp & 1) cp--; }
    else if ((cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E)) { if (!(cp & 1)) cp--; }
    appendCp(o, cp);
  }
  return o;
}

static inline Color blend(Color bg, Color fg, uint8_t a) {  // a 0..15
  if (a >= 15) return fg;
  if (a == 0) return bg;
  uint32_t ia = 15 - a;
  uint32_t r = (((fg >> 11) & 31) * a + ((bg >> 11) & 31) * ia + 7) / 15;
  uint32_t g = (((fg >> 5) & 63) * a + ((bg >> 5) & 63) * ia + 7) / 15;
  uint32_t b = ((fg & 31) * a + (bg & 31) * ia + 7) / 15;
  return (Color)((r << 11) | (g << 5) | b);
}

Strip::Strip(int x, int y, int w, int h, Color bg) : x0_(x), y0_(y), w_(w), h_(h) {
  if (w_ > W) w_ = W;
  if (w_ * h_ > MAX_PIXELS) h_ = MAX_PIXELS / w_;
  bg_ = bg;
  bandH_ = 0;
  count_ = 0;
}

void Strip::fill(int x, int y, int w, int h, Color c) {
  if (count_ >= MAX_OPS) return;
  Op& o = g_ops[count_++];
  o.kind = Op::FILL; o.color = c;
  o.x = (int16_t)x; o.y = (int16_t)y; o.w = (int16_t)w; o.h = (int16_t)h;
}

int Strip::text(const Font& f, int x, int baseline, const char* s, Color c, int maxWidth, int tracking) {
  if (count_ < MAX_OPS) {
    Op& o = g_ops[count_++];
    o.kind = Op::TEXT; o.color = c;
    o.x = (int16_t)x; o.y = (int16_t)baseline; o.w = (int16_t)maxWidth; o.h = 0;
    o.tracking = (int8_t)tracking;
    o.font = &f;
    o.text = s;
  }
  return drawText(f, x, baseline, s, c, maxWidth, tracking);      // no band is open: it only measures
}

void Strip::dot(int cx, int cy, int d, Color c) {
  if (count_ >= MAX_OPS) return;
  Op& o = g_ops[count_++];
  o.kind = Op::DOT; o.color = c;
  o.x = (int16_t)cx; o.y = (int16_t)cy; o.w = (int16_t)d; o.h = 0;
}

void Strip::drawFill(int x, int y, int w, int h, Color c) {
  int ax = x - x0_, ay = y - bandY_;
  if (ax < 0) { w += ax; ax = 0; }
  if (ay < 0) { h += ay; ay = 0; }
  if (ax + w > w_) w = w_ - ax;
  if (ay + h > bandH_) h = bandH_ - ay;
  for (int j = 0; j < h; j++) {
    uint16_t* row = g_buf + (ay + j) * w_ + ax;
    for (int i = 0; i < w; i++) row[i] = c;
  }
}

int Strip::drawText(const Font& f, int x, int baseline, const char* s, Color c, int maxWidth, int tracking) {
  const Glyph* ell = nullptr;
  int limit64 = 0;
  bool cut = false;
  if (maxWidth > 0 && textWidth(f, s, tracking) > maxWidth) {
    cut = true;
    ell = findGlyph(f, 0x2026);
    int ellW = ell ? ell->adv : 3 * (findGlyph(f, '.') ? findGlyph(f, '.')->adv : 0);
    limit64 = maxWidth * 64 - ellW;
  }
  int x64 = x * 64;
  int start64 = x64;
  auto draw = [&](const Glyph* g) {
    int gx = ((x64 + 32) >> 6) + g->xo - x0_;
    int gy = baseline - g->yo - bandY_;
    int stride = (g->w + 1) / 2;
    const uint8_t* src = f.bmp + g->off;
    for (int j = 0; j < g->h; j++) {
      int py = gy + j;
      if (py < 0 || py >= bandH_) continue;
      const uint8_t* row = src + j * stride;
      uint16_t* dst = g_buf + py * w_;
      for (int i = 0; i < g->w; i++) {
        int px = gx + i;
        if (px < 0 || px >= w_) continue;
        uint8_t a = (i & 1) ? (row[i >> 1] & 15) : (row[i >> 1] >> 4);
        if (a) dst[px] = blend(dst[px], c, a);
      }
    }
    x64 += g->adv + tracking * 64;
  };
  const Glyph* last = nullptr;
  while (*s) {
    const Glyph* g = glyphFor(f, nextCp(s));
    if (!g) continue;
    x64 += kern64(f, last, g);
    last = g;
    if (cut && (x64 - start64) + g->adv > limit64) {
      if (ell) draw(ell);
      else if (const Glyph* d = findGlyph(f, '.')) { draw(d); draw(d); draw(d); }
      break;
    }
    draw(g);
  }
  return (x64 + 63) >> 6;
}

void Strip::drawDot(int cx, int cy, int d, Color c) {
  // (cx, cy) is the centre in continuous coordinates; 4x4 samples per pixel, in 1/8 px units
  int r = d * 4;
  for (int y = cy - d / 2 - 1; y <= cy + d / 2; y++) {
    for (int x = cx - d / 2 - 1; x <= cx + d / 2; x++) {
      int ax = x - x0_, ay = y - bandY_;
      if (ax < 0 || ay < 0 || ax >= w_ || ay >= bandH_) continue;
      int hit = 0;
      for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++) {
          int dx = x * 8 + sx * 2 + 1 - cx * 8;
          int dy = y * 8 + sy * 2 + 1 - cy * 8;
          if (dx * dx + dy * dy <= r * r) hit++;
        }
      if (hit) g_buf[ay * w_ + ax] = blend(g_buf[ay * w_ + ax], c, (uint8_t)(hit * 15 / 16));
    }
  }
}

void Strip::push() {
  if (w_ <= 0) return;
  const int most = BAND_PIXELS / w_;
  for (int done = 0; done < h_; done += bandH_) {
    bandY_ = y0_ + done;
    bandH_ = h_ - done < most ? h_ - done : most;
    for (int i = 0, n = w_ * bandH_; i < n; i++) g_buf[i] = bg_;
    for (int i = 0; i < count_; i++) {
      const Op& o = g_ops[i];
      if (o.kind == Op::FILL) drawFill(o.x, o.y, o.w, o.h, o.color);
      else if (o.kind == Op::TEXT) drawText(*o.font, o.x, o.y, o.text.c_str(), o.color, o.w, o.tracking);
      else drawDot(o.x, o.y, o.w, o.color);
    }
    lcdPush(x0_, bandY_, w_, bandH_, g_buf);
  }
  bandH_ = 0;
}

void fillRect(int x, int y, int w, int h, Color c) {
  while (h > 0) {
    int rows = Strip::MAX_PIXELS / w;
    if (rows > h) rows = h;
    Strip s(x, y, w, rows, c);
    s.push();
    y += rows;
    h -= rows;
  }
}

}  // namespace gfx
