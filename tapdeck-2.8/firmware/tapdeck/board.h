// Display, backlight and touch of the NiceMCU-32S-DEV_2.8IPS.
#pragma once
#include <stdint.h>

namespace board {

void begin();                    // leaves the backlight off
void backlight(int percent);
// One finger: true while it is down, with its position.
bool touch(int& x, int& y);
// Draws a piece of the album cover unless the cover area was wiped since `epoch`.
bool pushArt(int epoch, int x, int y, int w, int h, const uint16_t* pixels);

}  // namespace board
