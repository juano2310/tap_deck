// Memory the first ESP32 has left over: what the program does not fill of the memory it runs from.
// It can only be read and written a whole word at a time, so the rest of the firmware cannot use
// it; tables of 32-bit numbers can. On other chips, and once it is full, this is the usual memory.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace spare {

volatile uint32_t* take(size_t words);        // all zero; nullptr when there is none of either kind
void give(volatile uint32_t* p);

}  // namespace spare
