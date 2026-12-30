// Display, backlight, touch and the shared I2C bus of the Waveshare ESP32-S3-Touch-LCD-3.5.
#pragma once
#include <stdint.h>

namespace board {

void begin();                    // leaves the backlight off
void backlight(int percent);
// One finger: true while it is down, with its position.
bool touch(int& x, int& y);
// Draws a piece of the album cover unless the cover area was wiped since `epoch`.
bool pushArt(int epoch, int x, int y, int w, int h, const uint16_t* pixels);

// Touch and the card reader share one I2C bus and run in different tasks. Hold this while
// sending a request and reading its answer out of Wire's buffer.
struct I2cLock {
  I2cLock();
  ~I2cLock();
};

}  // namespace board
