// Firmware update: takes a new image in pieces, from the web API or from Bluetooth, and switches to
// it only when all of it arrived, its checksum is right and it is for this board.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>

namespace updater {

// size of the image; sha256 of it (32 bytes) or nullptr when the sender did not give one.
bool begin(uint32_t size, const uint8_t* sha256, std::string& error);
bool write(const uint8_t* data, size_t n, std::string& error);
bool finish(std::string& error);      // true: the new firmware runs after a restart
void abort();
bool active();
int percent();                        // 0..100, -1 when no update is running
uint32_t received();

// A new version is on trial until this is called; if it crashes or hangs before that, the old one comes back.
void confirmRunning();

}  // namespace updater
