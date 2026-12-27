// Keeps Wi-Fi quick, and on the first ESP32 at full strength.
#pragma once

namespace radio {

void steady(bool shared); // call it all the time, from loop(). shared: a phone is linked over Bluetooth
int correction();         // how far the chip has moved its own transmit power; 0 is as at the start

// The chip measures at each start how much power each of its 24 transmit settings needs. This is the
// highest of the 24 numbers: about 27 to 30 on a healthy board. From 57 on, the measuring failed and the
// board sends far weaker than it could. -128 when it is not known, as on the other chips.
int calibration();

}  // namespace radio
