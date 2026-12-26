#include "knob.h"

#include <Arduino.h>

#include "nfc.h"

namespace knob {

namespace {

// The board runs Adafruit's "seesaw" firmware: a request names a module and one of its registers, the
// answer is there a moment later. Numbers come with the high byte first.
const uint8_t ADDRESS = 0x36;
const uint8_t STATUS = 0x00, STATUS_CHIP = 0x01;
const uint8_t GPIO = 0x01, GPIO_INPUT = 0x03, GPIO_READ = 0x04, GPIO_HIGH = 0x05, GPIO_PULL = 0x0B;
const uint8_t ENCODER = 0x11, ENCODER_POSITION = 0x30;
const uint8_t BUTTON = 0x01;        // the knob's switch is pin 24: the lowest bit of the first byte

bool there = false, held = false;
int32_t last = 0;
int misses = 0;
uint32_t lookAt = 0, pollAt = 0;
bool turn = false;

bool ask(uint8_t module, uint8_t reg, uint8_t* out, uint8_t n) {
  const uint8_t request[] = {module, reg};
  if (!nfc::busWrite(ADDRESS, request, sizeof(request))) return false;
  delay(1);
  return nfc::busRead(ADDRESS, out, n);
}

bool position(int32_t& p) {
  uint8_t b[4];
  if (!ask(ENCODER, ENCODER_POSITION, b, 4)) return false;
  p = (int32_t)((uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3]);
  return true;
}

bool find() {
  uint8_t chip;
  if (!ask(STATUS, STATUS_CHIP, &chip, 1)) return false;
  if (chip != 0x55 && (chip < 0x84 || chip > 0x89)) return false;     // the chips seesaw runs on
  for (uint8_t reg : {GPIO_INPUT, GPIO_PULL, GPIO_HIGH}) {            // the switch closes to ground
    const uint8_t set[] = {GPIO, reg, BUTTON, 0, 0, 0};
    if (!nfc::busWrite(ADDRESS, set, sizeof(set))) return false;
    delay(1);
  }
  return position(last);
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
  if (now - pollAt < 15) return true;
  pollAt = now;
  turn = !turn;                     // the turning and the pressing by turns: each every 30 ms
  bool ok;
  if (turn) {
    int32_t p;
    ok = position(p);
    if (ok && p != last) {
      int32_t d = last - p;         // the board counts down when it is turned clockwise
      last = p;
      if (d >= -30 && d <= 30) steps = (int)d;      // more than that is a board that started anew
    }
  } else {
    uint8_t b[4];
    ok = ask(GPIO, GPIO_READ, b, 4);
    if (ok) {
      bool down = !(b[0] & BUTTON);
      pressed = down && !held;
      held = down;
    }
  }
  misses = ok ? 0 : misses + 1;
  if (misses >= 10) {
    there = false;
    lookAt = now + 1000;
    Serial.printf("[knob] lost\n");
  }
  return there;
}

}  // namespace knob
