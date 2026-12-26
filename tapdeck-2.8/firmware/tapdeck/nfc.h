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

}  // namespace nfc
