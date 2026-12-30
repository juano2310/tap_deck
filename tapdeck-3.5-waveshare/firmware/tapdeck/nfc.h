// PN532 NFC reader on I2C. Reads and writes the link or the game on NTAG213/215/216 cards.
#pragma once
#include <stdint.h>
#include <string>

#include "ndef.h"

namespace nfc {

bool begin();                                   // true when a PN532 answered
bool present(uint8_t* uid, uint8_t& uidLen);    // true while a card is in the field (and selects it)
std::string effort();                           // what it took to read the last card, for the log

enum Result { OK = 0, EMPTY, NOT_SUPPORTED, TOO_SMALL, FAILED };
// Call both right after present() returned true.
Result readCard(ndef::Kind& kind, std::string& text);
Result writeCard(bool game, const std::string& text, int& usedBytes, int& capacityBytes);

// The volume knob hangs on the reader's wires (knob.cpp). One message each, whole; false when the
// device did not take or give all of it.
bool busWrite(uint8_t address, const uint8_t* data, uint8_t n);
bool busRead(uint8_t address, uint8_t* data, uint8_t n);

}  // namespace nfc
