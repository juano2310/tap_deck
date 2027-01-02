// The volume knob, on the card reader's wires: Adafruit's I2C rotary encoder breakout (5880 or 4991) or
// Arduino's Modulino Knob (ABX00107).
// A device without one works the same: it is looked for now and then, at no cost worth mentioning.
#pragma once

namespace knob {

// Call it often, from one task. `steps` is how many clicks the knob was turned since the last call,
// clockwise counted up; `pressed` is true once for each press. False when there is no knob.
bool poll(int& steps, bool& pressed);

}  // namespace knob
