// Keeps Wi-Fi quick, and on the first ESP32 at full strength.
#pragma once

namespace radio {

void steady(bool shared); // call it all the time, from loop(). shared: a phone is linked over Bluetooth
int correction();         // how far the chip has moved its own transmit power; 0 is as at the start

}  // namespace radio
