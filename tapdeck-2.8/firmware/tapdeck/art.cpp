#include "art.h"

#include <stdlib.h>
#include <string.h>

#include "gfx.h"
#include "spare.h"
extern "C" {
#include "tjpgd.h"
}

namespace art {

namespace {

const int WIN = 18;  // most target rows kept open while a row of JPEG blocks arrives

struct Job {
  ReadFn read; void* rctx;
  PushFn push; void* pctx;
  bool stop;
  int x, y, tw, th;      // where the picture goes, and how large it gets there
  int dw, dh;            // decoded size after TJpgDec's own 1/2, 1/4, 1/8 step
  int16_t* mapX; int16_t* mapY;   // source column/row -> target column/row, -1 outside the crop
  uint8_t* cntX; uint8_t* cntY;   // how many source columns/rows land on each target
  // One line of tw sums per open target row, 10 bits each of R, G, B (6-bit samples). Each line
  // is a piece of memory of its own: beside Bluetooth the board without extra memory seldom has
  // 14 KB in one piece, and a cover that found none was not drawn at all. They are whole words, so
  // they lie in memory nothing else can use (spare.h).
  volatile uint32_t* acc[WIN];
  int win;               // how many of them this picture needs
  uint16_t* row;
  int nextRow;           // first target row not yet drawn
  bool down;             // true: averaging down, false: nearest-neighbour up
};

size_t input(JDEC* jd, uint8_t* buf, size_t n) {
  Job* j = (Job*)jd->device;
  // The decoder takes fewer bytes than it asked for as the end of the file. From the network
  // they come in pieces, so read on until it has them all.
  size_t got = 0;
  while (got < n) {
    size_t r = j->read(j->rctx, buf ? buf + got : nullptr, n - got);
    if (!r) break;
    got += r;
  }
  return got;
}

void emitRow(Job* j, int ty) {
  volatile uint32_t* a = j->acc[ty % j->win];
  int ny = j->cntY[ty];
  for (int tx = 0; tx < j->tw; tx++) {
    int n = ny * j->cntX[tx];
    if (n <= 0) { j->row[tx] = gfx::BG; a[tx] = 0; continue; }
    uint32_t v = a[tx];
    uint32_t r = ((v >> 20) & 1023) / n, g = ((v >> 10) & 1023) / n, b = (v & 1023) / n;
    j->row[tx] = (uint16_t)(((r >> 1) << 11) | (g << 5) | (b >> 1));
    a[tx] = 0;
  }
  if (!j->stop && !j->push(j->pctx, j->x, j->y + ty, j->tw, 1, j->row)) j->stop = true;
}

int outputDown(JDEC* jd, void* bitmap, JRECT* rc) {
  Job* j = (Job*)jd->device;
  // rows above this block's row of blocks are complete: draw them and free their slots
  if (rc->top < j->dh) {
    int done = j->mapY[rc->top];
    if (done < 0) done = (rc->top * 2 < j->dh) ? 0 : j->th;
    while (j->nextRow < done && j->nextRow < j->th) emitRow(j, j->nextRow++);
  }
  const uint8_t* p = (const uint8_t*)bitmap;
  for (int sy = rc->top; sy <= rc->bottom; sy++) {
    int ty = (sy < j->dh) ? j->mapY[sy] : -1;
    if (ty < 0 || ty < j->nextRow || ty >= j->nextRow + j->win) { p += 3 * (rc->right - rc->left + 1); continue; }
    volatile uint32_t* a = j->acc[ty % j->win];
    for (int sx = rc->left; sx <= rc->right; sx++, p += 3) {
      int tx = (sx < j->dw) ? j->mapX[sx] : -1;
      if (tx < 0) continue;
      a[tx] = a[tx] + (((uint32_t)(p[0] >> 2) << 20) | ((uint32_t)(p[1] >> 2) << 10) | (uint32_t)(p[2] >> 2));
    }
  }
  return j->stop ? 0 : 1;
}

int outputUp(JDEC* jd, void* bitmap, JRECT* rc) {
  Job* j = (Job*)jd->device;
  const uint8_t* base = (const uint8_t*)bitmap;
  int bw = rc->right - rc->left + 1;
  // mapX/mapY hold, for each target column/row, the source column/row it shows
  for (int ty = 0; ty < j->th; ty++) {
    int sy = j->mapY[ty];
    if (sy < rc->top || sy > rc->bottom) continue;
    int n = 0, first = -1;
    for (int tx = 0; tx < j->tw; tx++) {
      int sx = j->mapX[tx];
      if (sx < rc->left || sx > rc->right) continue;
      const uint8_t* p = base + 3 * ((sy - rc->top) * bw + (sx - rc->left));
      if (first < 0) first = tx;
      j->row[n++] = gfx::rgb(p[0], p[1], p[2]);
    }
    if (n && !j->push(j->pctx, j->x + first, j->y + ty, n, 1, j->row)) return 0;
  }
  return 1;
}

// The ground on both sides of a picture that is not square, or above and below it.
void drawMargins(Job* j, int x, int y, int size) {
  for (int i = 0; i < size; i++) j->row[i] = gfx::BG;
  int left = j->x - x, right = size - left - j->tw, above = j->y - y;
  for (int i = 0; i < size && !j->stop; i++) {
    bool ok = true;
    if (i < above || i >= above + j->th) ok = j->push(j->pctx, x, y + i, size, 1, j->row);
    else {
      if (left) ok = j->push(j->pctx, x, y + i, left, 1, j->row);
      if (ok && right) ok = j->push(j->pctx, j->x + j->tw, y + i, right, 1, j->row);
    }
    if (!ok) j->stop = true;
  }
}

// ---- with memory to spare
//
// Each pixel of the cover is the mean of just the part of the picture it covers, edges counted by how
// much of them it covers. The way above gives a pixel whole columns, of which some get two and some
// one when a picture is only a little larger than the square, and that bends what is round.
// The picture goes through here a row of blocks at a time, so it shows as it arrives.

struct Fine {
  ReadFn read; void* rctx;
  PushFn push; void* pctx;
  bool stop;
  int x, y, size;
  int sw, sh, ox, oy;    // the part of the decoded picture that is shown
  int tw, th, tx, ty;    // how large it gets, and where in the square
  int dw, dh;            // decoded size
  uint8_t* band;         // the lines of one row of blocks, 3 bytes a pixel
  int bandTop, bandRows;
  uint16_t* from;        // per target column: the first source column in it
  uint16_t* count;       // how many there are
  uint16_t* weight;      // of each of them, one after the other; those of a column add up to 256
  uint16_t* line;        // a source line, scaled across: 8 bits and 8 more behind the point
  uint32_t* sum;         // of the lines in the target row being filled
  int row;               // that row
  uint16_t* out;         // rows that are done, to go on the screen together
  int outTop, outRows;
};
const int OUT_ROWS = 16;

size_t fineInput(JDEC* jd, uint8_t* buf, size_t n) {
  Fine* f = (Fine*)jd->device;
  size_t got = 0;
  while (got < n) {
    size_t r = f->read(f->rctx, buf ? buf + got : nullptr, n - got);
    if (!r) break;
    got += r;
  }
  return got;
}

uint16_t to565(uint32_t r, uint32_t g, uint32_t b) {        // from 8 bits, to the nearest
  return (uint16_t)(((r * 249 + 1014) >> 11) << 11 | ((g * 253 + 505) >> 10) << 5 | ((b * 249 + 1014) >> 11));
}

void fineSend(Fine* f) {
  if (f->outRows && !f->stop && !f->push(f->pctx, f->x, f->y + f->outTop, f->size, f->outRows, f->out)) f->stop = true;
  f->outTop += f->outRows;
  f->outRows = 0;
}

// The next row of the square. Every pixel of it is on the ground until told otherwise.
uint16_t* fineRow(Fine* f) {
  if (f->outRows == OUT_ROWS) fineSend(f);
  uint16_t* r = f->out + f->outRows++ * f->size;
  if (f->tw < f->size)
    for (int i = 0; i < f->size; i++) r[i] = gfx::BG;
  return r;
}

void fineEmit(Fine* f) {                  // f->sum is the whole row, its weights adding up to sh
  uint16_t* r = fineRow(f) + f->tx;
  const uint32_t* s = f->sum;
  const uint32_t inv = (uint32_t)(0x1000000 / f->sh);      // 1 / sh, 24 bits behind the point
  for (int i = 0; i < f->tw; i++, s += 3) {
    uint32_t c[3];
    for (int k = 0; k < 3; k++) {
      uint32_t v = (uint32_t)(((uint64_t)s[k] * inv + 0x80000000u) >> 32);
      c[k] = v > 255 ? 255 : v;
    }
    r[i] = to565(c[0], c[1], c[2]);
  }
  memset(f->sum, 0, f->tw * 3 * sizeof(uint32_t));
  f->row++;
}

void fineLine(Fine* f, int sy, const uint8_t* px) {
  sy -= f->oy;
  if (sy < 0 || sy >= f->sh) return;
  px += f->ox * 3;
  if (f->sw == f->tw && f->sh == f->th) { // as large as it gets already
    uint16_t* r = fineRow(f) + f->tx;
    for (int i = 0; i < f->tw; i++, px += 3) r[i] = to565(px[0], px[1], px[2]);
    f->row++;
    return;
  }
  uint16_t* l = f->line;
  const uint16_t* w = f->weight;
  for (int i = 0; i < f->tw; i++, l += 3) {
    const uint8_t* p = px + f->from[i] * 3;
    uint32_t r = 0, g = 0, b = 0;
    for (int n = f->count[i]; n > 0; n--, p += 3, w++) { r += *w * p[0]; g += *w * p[1]; b += *w * p[2]; }
    l[0] = (uint16_t)r; l[1] = (uint16_t)g; l[2] = (uint16_t)b;
  }
  // This line goes from sy * th to (sy + 1) * th, a target row from row * sh to (row + 1) * sh.
  int at = sy * f->th;
  const int end = at + f->th;
  while (at < end && f->row < f->th) {
    int rowEnd = (f->row + 1) * f->sh, to = end < rowEnd ? end : rowEnd;
    uint32_t part = to - at;
    for (int i = 0; i < f->tw * 3; i++) f->sum[i] += part * f->line[i];
    at = to;
    if (at == rowEnd) fineEmit(f);
  }
}

void fineBand(Fine* f) {
  for (int i = 0; i < f->bandRows && !f->stop; i++) fineLine(f, f->bandTop + i, f->band + i * f->dw * 3);
  f->bandRows = 0;
  fineSend(f);
}

int fineOutput(JDEC* jd, void* bitmap, JRECT* rc) {
  Fine* f = (Fine*)jd->device;
  if (f->bandRows && rc->top != f->bandTop) fineBand(f);
  f->bandTop = rc->top;
  const uint8_t* p = (const uint8_t*)bitmap;
  const int w = rc->right - rc->left + 1, take = rc->left >= f->dw ? 0 : rc->left + w > f->dw ? f->dw - rc->left : w;
  int rows = 0;
  for (int y = rc->top; y <= rc->bottom && y < f->dh; y++, p += w * 3) memcpy(f->band + (rows++ * f->dw + rc->left) * 3, p, take * 3);
  if (rows > f->bandRows) f->bandRows = rows;
  return f->stop ? 0 : 1;
}

// -2 when there is not enough memory after all.
int drawFine(JDEC& jd, Fine& f, int size, bool whole) {
  int scale = 0;
  for (int s = 3; s >= 0; s--) {
    bool wide = (int)(jd.width >> s) >= size, high = (int)(jd.height >> s) >= size;
    if (whole ? wide || high : wide && high) { scale = s; break; }
  }
  f.dw = jd.width >> scale;
  f.dh = jd.height >> scale;
  f.size = f.tw = f.th = size;
  f.sw = f.sh = f.dw < f.dh ? f.dw : f.dh;
  if (whole) {
    int longer = f.dw < f.dh ? f.dh : f.dw;
    f.sw = f.dw;
    f.sh = f.dh;
    f.tw = (f.sw * size + longer - 1) / longer;
    f.th = (f.sh * size + longer - 1) / longer;
  }
  f.ox = (f.dw - f.sw) / 2; f.oy = (f.dh - f.sh) / 2;
  f.tx = (size - f.tw) / 2; f.ty = (size - f.th) / 2;
  const int lines = ((jd.msy * 8) >> scale) + 1;
  f.band = (uint8_t*)malloc(lines * f.dw * 3);
  f.from = (uint16_t*)malloc(size * sizeof(uint16_t));
  f.count = (uint16_t*)malloc(size * sizeof(uint16_t));
  f.weight = (uint16_t*)malloc((f.sw + 2 * size) * sizeof(uint16_t));
  f.line = (uint16_t*)malloc(size * 3 * sizeof(uint16_t));
  f.sum = (uint32_t*)calloc(size * 3, sizeof(uint32_t));
  f.out = (uint16_t*)malloc(OUT_ROWS * size * sizeof(uint16_t));
  int rcode = -2;
  if (f.band && f.from && f.count && f.weight && f.line && f.sum && f.out) {
    uint16_t* w = f.weight;
    for (int t = 0; t < f.tw; t++) {
      int a = t * f.sw, b = a + f.sw, first = a / f.tw, last = (b - 1) / f.tw, given = 0;
      f.from[t] = (uint16_t)first;
      f.count[t] = (uint16_t)(last - first + 1);
      for (int s = first; s <= last; s++) {               // rounded so that they always add up to 256
        int to = (s + 1) * f.tw < b ? (s + 1) * f.tw : b, upTo = ((to - a) * 256 + f.sw / 2) / f.sw;
        *w++ = (uint16_t)(upTo - given);
        given = upTo;
      }
    }
    for (int i = 0; i < f.ty; i++) { uint16_t* r = fineRow(&f); for (int k = 0; k < size; k++) r[k] = gfx::BG; }
    rcode = jd_decomp(&jd, fineOutput, (uint8_t)scale);
    if (rcode == JDR_OK) {
      fineBand(&f);
      while (!f.stop && f.outTop + f.outRows < size) { uint16_t* r = fineRow(&f); for (int k = 0; k < size; k++) r[k] = gfx::BG; }
      fineSend(&f);
      if (f.stop) rcode = JDR_INTR;
    }
  }
  free(f.band); free(f.from); free(f.count); free(f.weight); free(f.line); free(f.sum); free(f.out);
  return rcode;
}

}  // namespace

int drawJpeg(ReadFn read, void* ctx, PushFn push, void* pushCtx, int x, int y, int size, bool whole) {
  if (gfx::ROOMY) {
    Fine f = {};
    f.read = read; f.rctx = ctx; f.push = push; f.pctx = pushCtx; f.x = x; f.y = y;
    void* work = malloc(TJPGD_WORKSPACE_SIZE);
    if (!work) return -1;
    JDEC jd;
    int rcode = jd_prepare(&jd, fineInput, work, TJPGD_WORKSPACE_SIZE, &f);
    if (rcode == JDR_OK) rcode = drawFine(jd, f, size, whole);
    free(work);
    return rcode == -2 ? -1 : rcode;
  }
  Job j;
  memset(&j, 0, sizeof(j));
  j.read = read; j.rctx = ctx; j.push = push; j.pctx = pushCtx;
  j.x = x; j.y = y; j.tw = j.th = size;
  void* work = malloc(TJPGD_WORKSPACE_SIZE);
  JDEC jd;
  if (!work) return -1;
  int rcode = jd_prepare(&jd, input, work, TJPGD_WORKSPACE_SIZE, &j);
  if (rcode != JDR_OK) { free(work); return rcode; }

  int scale = 0;
  for (int s = 3; s >= 0; s--) {
    bool wide = (int)(jd.width >> s) >= size, high = (int)(jd.height >> s) >= size;
    if (whole ? wide || high : wide && high) { scale = s; break; }
  }
  j.dw = jd.width >> scale;
  j.dh = jd.height >> scale;
  int shorter = j.dw < j.dh ? j.dw : j.dh, longer = j.dw < j.dh ? j.dh : j.dw;
  int side = whole ? longer : shorter;      // the one that gets as long as the square
  int sw = shorter, sh = shorter;           // the part of the picture that is shown: a square from its centre
  if (whole) {
    sw = j.dw;
    sh = j.dh;
    j.tw = (sw * size + side - 1) / side;   // rounded up: see acc for how many pixels may land on one
    j.th = (sh * size + side - 1) / side;
    j.x += (size - j.tw) / 2;
    j.y += (size - j.th) / 2;
  }
  int ox = (j.dw - sw) / 2, oy = (j.dh - sh) / 2;
  j.down = side >= size && side < size * 4;
  j.row = (uint16_t*)malloc(size * sizeof(uint16_t));
  bool ok = j.row != nullptr;

  if (ok && j.down) {
    j.mapX = (int16_t*)malloc(j.dw * sizeof(int16_t));
    j.mapY = (int16_t*)malloc(j.dh * sizeof(int16_t));
    j.cntX = (uint8_t*)calloc(size, 1);
    j.cntY = (uint8_t*)calloc(size, 1);
    // A row of blocks is 8 or 16 lines of the file high, fewer once the decoder has halved it,
    // and never fills more target rows than that. Two more, as before.
    j.win = ((jd.msy * 8) >> scale) + 2;
    if (j.win > WIN) j.win = WIN;
    ok = j.mapX && j.mapY && j.cntX && j.cntY;
    for (int i = 0; ok && i < j.win; i++) {
      j.acc[i] = spare::take(size);
      ok = j.acc[i] != nullptr;
    }
    if (ok) {
      for (int s = 0; s < j.dw; s++) {
        int t = (s < ox || s >= ox + sw) ? -1 : (int)((long)(s - ox) * j.tw / sw);
        j.mapX[s] = (int16_t)t;
        if (t >= 0) j.cntX[t]++;
      }
      for (int s = 0; s < j.dh; s++) {
        int t = (s < oy || s >= oy + sh) ? -1 : (int)((long)(s - oy) * j.th / sh);
        j.mapY[s] = (int16_t)t;
        if (t >= 0) j.cntY[t]++;
      }
    }
  } else if (ok) {
    j.mapX = (int16_t*)malloc(size * sizeof(int16_t));
    j.mapY = (int16_t*)malloc(size * sizeof(int16_t));
    ok = j.mapX && j.mapY;
    if (ok)
      for (int t = 0; t < size; t++) {
        if (t < j.tw) j.mapX[t] = (int16_t)(ox + (long)t * sw / j.tw);
        if (t < j.th) j.mapY[t] = (int16_t)(oy + (long)t * sh / j.th);
      }
  }

  if (ok) {
    if (whole) drawMargins(&j, x, y, size);
    rcode = jd_decomp(&jd, j.down ? outputDown : outputUp, (uint8_t)scale);
    if (rcode == JDR_OK && j.down)
      while (j.nextRow < j.th) emitRow(&j, j.nextRow++);
  } else {
    rcode = -1;
  }
  for (int i = 0; i < WIN; i++) spare::give(j.acc[i]);
  free(j.mapX); free(j.mapY); free(j.cntX); free(j.cntY); free(j.row); free(work);
  return rcode;
}

}  // namespace art
