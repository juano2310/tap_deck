// PN532 NFC reader on I2C. Reads and writes the link on NTAG213/215/216 cards.
#pragma once
#include <stdint.h>
#include <string>

namespace nfc {

bool begin();                                   // true when a PN532 answered
bool present(uint8_t* uid, uint8_t& uidLen);    // true while a card is in the field (and selects it)

enum Result { OK = 0, EMPTY, NOT_SUPPORTED, TOO_SMALL, FAILED };
// Call both right after present() returned true.
Result readLink(std::string& link);
Result writeLink(const std::string& link, int& usedBytes, int& capacityBytes);

// The volume knob hangs on the reader's wires (knob.cpp). One message each, whole; false when the
// device did not take or give all of it.
bool busWrite(uint8_t address, const uint8_t* data, uint8_t n);
bool busRead(uint8_t address, uint8_t* data, uint8_t n);

}  // namespace nfc
