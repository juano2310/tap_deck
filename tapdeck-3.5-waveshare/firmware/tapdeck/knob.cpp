#include "knob.h"

#include <Arduino.h>

#include "nfc.h"

namespace knob {

namespace {

// Arduino's Modulino Knob is only read, never asked: one answer of four bytes has the sort of board it is
// (twice the address it comes with, one of these two), the position with the low byte first, and the switch.
const uint8_t MODULINO[] = {0x3B, 0x3A};

bool there = false, held = false;
uint8_t address = 0;                // the one it answered at
int32_t last = 0;
int misses = 0;
uint32_t lookAt = 0, pollAt = 0;

bool read(uint8_t at, int32_t& p, bool& down) {
  uint8_t b[4];
  if (!nfc::busRead(at, b, 4)) return false;
  if (b[0] != MODULINO[0] * 2 && b[0] != MODULINO[1] * 2) return false;     // another device
  p = (int16_t)(b[1] | b[2] << 8);
  down = b[3] != 0;
  return true;
}

bool find() {
  for (uint8_t at : MODULINO) {
    bool down;
    if (!nfc::busWrite(at, nullptr, 0) || !read(at, last, down)) continue;
    address = at;
    return true;
  }
  return false;
}

}  // namespace

bool poll(int& steps, bool& pressed) {
  steps = 0;
  pressed = false;
  uint32_t now = millis();
  if (!there) {
    if ((int32_t)(now - lookAt) < 0) return false;
    lookAt = now + (now < 15000 ? 1000 : 10000);
    there = find();
    if (!there) return false;
    held = true;                    // whatever it is doing now is not a press
    misses = 0;
    Serial.printf("[knob] found\n");
  }
  if (now - pollAt < 30) return true;
  pollAt = now;
  int32_t p;
  bool down = held;
  bool ok = read(address, p, down);
  if (ok) {
    int d = (int16_t)(p - last);    // counts up clockwise, and starts over after 32767
    last = p;
    if (d >= -30 && d <= 30) steps = d;             // more than that is a board that started anew
  }
  pressed = down && !held;
  held = down;
  misses = ok ? 0 : misses + 1;
  if (misses >= 10) {
    there = false;
    lookAt = now + 1000;
    Serial.printf("[knob] lost\n");
  }
  return there;
}

}  // namespace knob
