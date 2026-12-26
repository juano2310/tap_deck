// NDEF on NFC Forum Type 2 tags (NTAG213/215/216): one URI record holding the album link.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace ndef {

// Bytes to write from page 4 on: 03 <len> <message> FE, padded to whole pages.
std::vector<uint8_t> buildUriTlv(const std::string& uri);

// Looks for the NDEF message TLV in tag memory (starting at page 4).
//  1: found, offset/length set (the message may run past n: read more, then call again)
//  0: no NDEF message on this tag
int findMessage(const uint8_t* mem, size_t n, size_t& offset, size_t& length);

// First URI (or link stored as text) in an NDEF message.
bool firstUri(const uint8_t* msg, size_t len, std::string& uri);

}  // namespace ndef
