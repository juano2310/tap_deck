// NDEF on NFC Forum Type 2 tags (NTAG213/215/216): one record. An album link is a URI record; a game is
// a text record, the kind Zaparoo reads and writes, so the card also works on a reader at the MiSTer.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>
#include <vector>

namespace ndef {

// Bytes to write from page 4 on: 03 <len> <message> FE, padded to whole pages.
std::vector<uint8_t> buildUriTlv(const std::string& uri);
std::vector<uint8_t> buildTextTlv(const std::string& text);

// Looks for the NDEF message TLV in tag memory (starting at page 4).
//  1: found, offset/length set (the message may run past n: read more, then call again)
//  0: no NDEF message on this tag
int findMessage(const uint8_t* mem, size_t n, size_t& offset, size_t& length);

enum Kind {
  NOTHING,
  LINK,      // a URI record, or a link stored as text
  GAME,      // text for Zaparoo: "@System/Title" or "**command"
  TEXT       // any other text. Zaparoo takes some of it for a game as well: "SNES/Title.sfc"
};
// What an NDEF message is for, and its text. A link in it counts before a game, and a game before
// other text.
Kind content(const uint8_t* msg, size_t len, std::string& out);

}  // namespace ndef
