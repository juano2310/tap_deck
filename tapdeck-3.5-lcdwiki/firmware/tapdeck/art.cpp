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

}  // namespace

int drawJpeg(ReadFn read, void* ctx, PushFn push, void* pushCtx, int x, int y, int size, bool whole) {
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
