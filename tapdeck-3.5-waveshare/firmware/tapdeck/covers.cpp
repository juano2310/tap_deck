#include "covers.h"

#include <stdlib.h>
#include <string.h>

#include "gfx.h"

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#include <esp_partition.h>
#endif

namespace {

// ---------------------------------------------------------------- the place in the flash

const uint32_t SECTOR = 4096;                // flash is erased in pieces of this size
const int SLOTS = 24;                        // most covers kept, where there is room for that many

#ifdef ESP_PLATFORM
const esp_partition_t* place;

uint32_t openPlace() {
  // The part Arduino's partition tables set aside for files. This firmware has none.
  place = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, nullptr);
  if (!place) place = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, nullptr);
  return place ? place->size : 0;
}
bool readAt(uint32_t at, void* to, size_t n) { return esp_partition_read(place, at, to, n) == ESP_OK; }
bool writeAt(uint32_t at, const void* from, size_t n) { return esp_partition_write(place, at, from, n) == ESP_OK; }
bool eraseAt(uint32_t at) { return esp_partition_erase_range(place, at, SECTOR) == ESP_OK; }
#else
// For the tests: as strict as flash, and as large as the board has it.
uint8_t place[0x80000];
uint32_t placeSize;

uint32_t openPlace() { return placeSize; }
bool readAt(uint32_t at, void* to, size_t n) { memcpy(to, place + at, n); return true; }
bool writeAt(uint32_t at, const void* from, size_t n) {
  for (size_t i = 0; i < n; i++) {
    if (place[at + i] != 0xFF) return false;                               // not erased before
    place[at + i] = ((const uint8_t*)from)[i];
  }
  return true;
}
bool eraseAt(uint32_t at) { memset(place + at, 0xFF, SECTOR); return true; }
#endif

// ---------------------------------------------------------------- the picture

struct Rgb { int r, g, b; };

// All three on the scale of green, 0 to 63, so that they weigh the same.
Rgb split(uint16_t c) { return {((c >> 11) & 31) * 63 / 31, (c >> 5) & 63, (c & 31) * 63 / 31}; }
int clamp(int v) { return v < 0 ? 0 : v > 63 ? 63 : v; }
uint16_t join(int r, int g, int b) {
  return (uint16_t)(((clamp(r) * 31 + 31) / 63) << 11 | clamp(g) << 5 | ((clamp(b) * 31 + 31) / 63));
}

// The colours of a square: its own two, then the ones at one third and two thirds between them.
void palette(uint16_t a, uint16_t b, uint16_t* out) {
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  out[0] = a;
  out[1] = b;
  out[2] = (uint16_t)(((2 * ar + br + 1) / 3) << 11 | ((2 * ag + bg + 1) / 3) << 5 | ((2 * ab + bb + 1) / 3));
  out[3] = (uint16_t)(((ar + 2 * br + 1) / 3) << 11 | ((ag + 2 * bg + 1) / 3) << 5 | ((ab + 2 * bb + 1) / 3));
}

// Picks the nearest of the four colours for each pixel. Returns how far off they are in all.
int match(const Rgb* px, uint16_t a, uint16_t b, uint32_t& picks) {
  uint16_t c[4];
  palette(a, b, c);
  Rgb p[4];
  for (int i = 0; i < 4; i++) p[i] = split(c[i]);
  int total = 0;
  picks = 0;
  for (int i = 0; i < 16; i++) {
    int best = 1 << 30, at = 0;
    for (int k = 0; k < 4; k++) {
      int dr = px[i].r - p[k].r, dg = px[i].g - p[k].g, db = px[i].b - p[k].b;
      int d = 3 * dr * dr + 6 * dg * dg + db * db;         // the eye minds green most, blue least
      if (d < best) { best = d; at = k; }
    }
    total += best;
    picks |= (uint32_t)at << (2 * i);
  }
  return total;
}

void pack(const uint16_t* src, int stride, uint32_t* out) {
  Rgb px[16];
  int sr = 0, sg = 0, sb = 0;
  for (int i = 0; i < 16; i++) {
    px[i] = split(src[(i >> 2) * stride + (i & 3)]);
    sr += px[i].r; sg += px[i].g; sb += px[i].b;
  }
  // The direction the colours spread in, by a few steps of the power method on their covariance.
  int c[6] = {};
  for (int i = 0; i < 16; i++) {
    int r = 16 * px[i].r - sr, g = 16 * px[i].g - sg, b = 16 * px[i].b - sb;
    r >>= 3; g >>= 3; b >>= 3;
    c[0] += r * r; c[1] += r * g; c[2] += r * b; c[3] += g * g; c[4] += g * b; c[5] += b * b;
  }
  float vr = 1, vg = 1, vb = 1;
  if (c[0] >= c[3] && c[0] >= c[5]) { vr = c[0]; vg = c[1]; vb = c[2]; }
  else if (c[3] >= c[5]) { vr = c[1]; vg = c[3]; vb = c[4]; }
  else { vr = c[2]; vg = c[4]; vb = c[5]; }
  for (int step = 0; step < 3; step++) {
    float r = vr * c[0] + vg * c[1] + vb * c[2], g = vr * c[1] + vg * c[3] + vb * c[4], b = vr * c[2] + vg * c[4] + vb * c[5];
    float m = r < 0 ? -r : r, n = g < 0 ? -g : g, o = b < 0 ? -b : b;
    if (n > m) m = n;
    if (o > m) m = o;
    if (m <= 0) break;
    vr = r / m; vg = g / m; vb = b / m;
  }
  int lo = 0, hi = 0;
  float least = 1e9f, most = -1e9f;
  for (int i = 0; i < 16; i++) {
    float d = px[i].r * vr + px[i].g * vg + px[i].b * vb;
    if (d < least) { least = d; lo = i; }
    if (d > most) { most = d; hi = i; }
  }
  uint16_t a = join(px[hi].r, px[hi].g, px[hi].b), b = join(px[lo].r, px[lo].g, px[lo].b);
  uint32_t picks;
  int off = match(px, a, b, picks);
  // With the picks made, the two colours that suit them best (least squares). Kept when better.
  for (int round = 0; round < 2 && off > 0; round++) {
    static const int weight[4] = {3, 0, 2, 1};
    int aa = 0, bb = 0, ab = 0, ar = 0, ag = 0, abl = 0, br = 0, bg = 0, bbl = 0;
    for (int i = 0; i < 16; i++) {
      int w = weight[(picks >> (2 * i)) & 3], v = 3 - w;
      aa += w * w; bb += v * v; ab += w * v;
      ar += w * px[i].r; ag += w * px[i].g; abl += w * px[i].b;
      br += v * px[i].r; bg += v * px[i].g; bbl += v * px[i].b;
    }
    int det = aa * bb - ab * ab;
    if (!det) break;
    auto solve = [&](int p, int q, int r, int s) { float x = 3.0f * (p * r - q * s) / det; return (int)(x < 0 ? 0 : x + 0.5f); };
    uint16_t a2 = join(solve(bb, ab, ar, br), solve(bb, ab, ag, bg), solve(bb, ab, abl, bbl));
    uint16_t b2 = join(solve(aa, ab, br, ar), solve(aa, ab, bg, ag), solve(aa, ab, bbl, abl));
    uint32_t picks2;
    int off2 = match(px, a2, b2, picks2);
    if (off2 >= off) break;
    off = off2; a = a2; b = b2; picks = picks2;
  }
  out[0] = (uint32_t)b << 16 | a;
  out[1] = picks;
}

// ---------------------------------------------------------------- the covers

// One lies right behind the other: seven only fit like that. So the piece of flash where one ends and
// the next begins belongs to both, and is put back for the other when it is erased for one of them.
// What is where is only known in memory: after a restart the place counts as empty.
struct Slot {
  uint64_t name;                             // 0: empty
  uint32_t turn;                             // when it was last drawn or taken in, in turns
};
Slot slots[SLOTS];
int count, side;                             // how many slots; pixels a side
uint32_t slotBytes, turns;
std::vector<uint64_t> wanted;
uint16_t* pictures;                          // with memory to spare they are here, as they are, and not in the flash

int filling = -1, nextRow;                   // the slot being filled, and the row it waits for
uint64_t fillingName;
uint32_t erased;                             // the place is erased for it up to here
uint16_t* rows;                              // the four rows being gathered

uint64_t nameOf(const std::string& s) {      // FNV-1a
  uint64_t h = 14695981039346656037ull;
  for (unsigned char c : s) h = (h ^ c) * 1099511628211ull;
  return h ? h : 1;
}

int find(uint64_t name) {
  for (int i = 0; i < count; i++)
    if (slots[i].name == name) return i;
  return -1;
}

bool isWanted(uint64_t name) {
  for (uint64_t w : wanted)
    if (w == name) return true;
  return false;
}

void stop() {
  free(rows);
  rows = nullptr;
  filling = -1;
}

// Erases the piece at `at` for the slot being filled, but for what is in it of the slots beside it.
bool clearPiece(uint32_t at) {
  uint32_t from = filling * slotBytes, to = from + slotBytes;
  uint32_t before = at < from ? from - at : 0, after = at + SECTOR > to ? at + SECTOR - to : 0;
  if (before && !(filling > 0 && slots[filling - 1].name)) before = 0;
  if (after && !(filling + 1 < count && slots[filling + 1].name)) after = 0;
  if (!before && !after) return eraseAt(at);
  uint8_t* others = (uint8_t*)malloc(before + after);
  bool ok = others && (!before || readAt(at, others, before)) && (!after || readAt(to, others + before, after));
  if (ok) {
    ok = eraseAt(at) && (!before || writeAt(at, others, before)) && (!after || writeAt(to, others + before, after));
    if (!ok) {                               // it is damaged now
      if (before) slots[filling - 1].name = 0;
      if (after) slots[filling + 1].name = 0;
    }
  }
  free(others);
  return ok;
}

}  // namespace

#ifndef ESP_PLATFORM
void covers::testPlace(uint32_t bytes) { placeSize = bytes; }
#endif

// Room for as many pictures as three quarters of the extra memory hold. Nothing to erase and nothing to pack:
// taking one in and drawing it again take a fraction of the time.
static int openMemory(size_t each) {
#ifdef ESP_PLATFORM
  size_t most = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM) / 4 * 3;
#else
  size_t most = SLOTS * each;
#endif
  int n = most / each < (size_t)SLOTS ? (int)(most / each) : SLOTS;
  if (n < 7) return 0;                       // the flash has room for those
#ifdef ESP_PLATFORM
  pictures = (uint16_t*)heap_caps_malloc(n * each, MALLOC_CAP_SPIRAM);
#else
  pictures = (uint16_t*)malloc(n * each);
#endif
  return pictures ? n : 0;
}

bool covers::begin(int size) {
  stop();
  memset(slots, 0, sizeof(slots));
  count = 0;
  free(pictures);
  pictures = nullptr;
  if (size <= 0 || size % 8) return false;
  side = size;
  if (gfx::ROOMY) count = openMemory((size_t)size * size * 2);
  if (count) return true;
  uint32_t bytes = openPlace();
  if (!bytes) return false;
  slotBytes = (uint32_t)size * size / 2;
  count = bytes / slotBytes < (uint32_t)SLOTS ? (int)(bytes / slotBytes) : SLOTS;
  return count > 0;
}

int covers::room() { return count; }

bool covers::have(const std::string& name) { return find(nameOf(name)) >= 0; }

void covers::keep(const std::vector<std::string>& names) {
  wanted.clear();
  for (const std::string& n : names) wanted.push_back(nameOf(n));
}

bool covers::kept(const std::string& name) { return isWanted(nameOf(name)); }

bool covers::draw(const std::string& name, art::PushFn push, void* ctx, int x, int y) {
  int at = find(nameOf(name));
  if (at < 0) return false;
  slots[at].turn = ++turns;
  if (pictures) {
    const int most = 40;                     // lines at a time: the screen is not held up for all of it
    const uint16_t* from = pictures + (size_t)at * side * side;
    for (int l = 0; l < side; l += most)
      if (!push(ctx, x, y + l, side, side - l < most ? side - l : most, from + l * side)) return false;
    return true;
  }
  uint32_t lineBytes = side * 2;
  uint32_t* line = (uint32_t*)malloc(lineBytes);
  uint16_t* out = (uint16_t*)malloc(side * 4 * sizeof(uint16_t));
  bool ok = line && out;
  for (int l = 0; ok && l < side / 4; l++) {
    ok = readAt(at * slotBytes + l * lineBytes, line, lineBytes);
    for (int i = 0; i < side / 4; i++) {
      uint32_t ends = line[i * 2], picks = line[i * 2 + 1];
      uint16_t c[4];
      palette((uint16_t)ends, (uint16_t)(ends >> 16), c);
      for (int k = 0; k < 16; k++, picks >>= 2) out[(k >> 2) * side + i * 4 + (k & 3)] = c[picks & 3];
    }
    ok = ok && push(ctx, x, y + l * 4, side, 4, out);
  }
  free(line);
  free(out);
  return ok;
}

bool covers::start(const std::string& name) {
  stop();
  if (!count) return false;
  fillingName = nameOf(name);
  int at = find(fillingName);                // the same one once more takes its own place
  for (int i = 0; at < 0 && i < count; i++)
    if (!slots[i].name) at = i;
  for (int pass = 0; at < 0 && pass < 2; pass++)           // the one unused for longest: of those not wanted, or else of all
    for (int i = 0; i < count; i++)
      if ((pass || !isWanted(slots[i].name)) && (at < 0 || slots[i].turn < slots[at].turn)) at = i;
  slots[at].name = 0;
  nextRow = 0;
  if (pictures) { filling = at; return true; }
  rows = (uint16_t*)malloc(side * 4 * sizeof(uint16_t));
  if (!rows) return false;
  filling = at;
  erased = at * slotBytes / SECTOR * SECTOR;
  return true;
}

bool covers::row(int y, int w, const uint16_t* px) {
  if (filling < 0 || y != nextRow || w != side) return false;
  if (pictures) {
    memcpy(pictures + ((size_t)filling * side + y) * side, px, side * sizeof(uint16_t));
    nextRow++;
    return true;
  }
  memcpy(rows + (y & 3) * side, px, side * sizeof(uint16_t));
  nextRow++;
  if ((y & 3) != 3) return true;
  // Its place is erased as the picture comes in: 0.05 s at a time, not noticed beside the network.
  uint32_t lineBytes = side * 2, at = filling * slotBytes + y / 4 * lineBytes;
  bool ok = true;
  while (ok && erased < at + lineBytes) { ok = clearPiece(erased); erased += SECTOR; }
  uint32_t piece[16];                        // 8 squares
  for (int i = 0; ok && i < side / 4; i += 8) {
    int n = side / 4 - i < 8 ? side / 4 - i : 8;
    for (int k = 0; k < n; k++) pack(rows + (i + k) * 4, side, piece + k * 2);
    ok = writeAt(at + i * 8, piece, n * 8);
  }
  if (!ok) stop();
  return ok;
}

bool covers::finish() {
  bool ok = filling >= 0 && nextRow == side;
  if (ok) slots[filling] = {fillingName, ++turns};
  stop();
  return ok;
}
