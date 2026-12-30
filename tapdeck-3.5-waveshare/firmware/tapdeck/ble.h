// Bluetooth LE link for the app: status, Wi-Fi setup and firmware update without a network.
// The first time, the phone or computer asks for the six-digit code on the screen.
#pragma once
#include <string>

namespace ble {

void begin();
bool connected();             // a phone or computer is linked right now
void quiet(bool on);         // not to be found for a moment: Wi-Fi has the radio to itself. Never cuts off a phone
std::string pairingCode();     // "123 456" while a new phone is pairing, otherwise empty

}  // namespace ble
