// Bluetooth LE link for the app: status, Wi-Fi setup and firmware update without a network.
// The first time, the phone or computer asks for the six-digit code on the screen.
#pragma once
#include <string>

namespace ble {

void begin();
bool connected();             // a phone or computer is linked right now
std::string pairingCode();     // "123 456" while a new phone is pairing, otherwise empty

}  // namespace ble
