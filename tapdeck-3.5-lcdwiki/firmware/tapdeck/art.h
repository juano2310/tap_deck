// Album art: decodes a baseline JPEG straight off the network and draws it scaled to a
// square on the LCD, a row at a time. Uses up to 20 KB of RAM while it runs, in pieces of 4 KB or less.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace art {

// Reads up to n bytes; with buf == nullptr it skips n bytes. Returns the count, 0 at the end.
typedef size_t (*ReadFn)(void* ctx, uint8_t* buf, size_t n);

// Draws w x h pixels (RGB565) at x, y. Returning false stops the decode: the cover is no
// longer wanted.
typedef bool (*PushFn)(void* ctx, int x, int y, int w, int h, const uint16_t* pixels);

// Fills the size x size square at (x, y), cropping the longer side. With `whole` nothing is cropped:
// the picture stands in the middle of the square, on the ground colour. Returns 0 when drawn,
// a TJpgDec code (1..8) if the file could not be decoded (progressive JPEGs give 8),
// -1 when out of memory.
int drawJpeg(ReadFn read, void* readCtx, PushFn push, void* pushCtx, int x, int y, int size, bool whole = false);

}  // namespace art
