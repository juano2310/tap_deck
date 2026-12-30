// The covers of the tracks around the one that plays, ready to be drawn. They are kept in the part of
// the flash memory that no program is in, at 4 bits per pixel, a quarter of their size on the screen:
// each square of 4 x 4 pixels has two colours of its own and two between them (the BC1 scheme graphics
// cards use). The 2.8" board has room for seven there: the one that plays, three before, three after.
// A board with megabytes of extra memory (gfx::ROOMY) keeps them in that instead, as they are.
// Only the network task uses this. Plain C++ but for the flash itself; also built on the host for tests.
#pragma once
#include <stdint.h>

#include <string>
#include <vector>

#include "art.h"

namespace covers {

// Finds the place for pictures of size x size pixels, a multiple of 4. False: there is none, and
// nothing below does anything.
bool begin(int size);
int room();                                  // how many covers fit
void testPlace(uint32_t bytes);              // only on the host: how large the place is

// A cover goes by a name of the caller's choice.
bool have(const std::string& name);
void keep(const std::vector<std::string>& names);      // these are not given up for another one
bool kept(const std::string& name);          // it is one of those
bool draw(const std::string& name, art::PushFn push, void* ctx, int x, int y);

// Taking one in: start(), its rows from the top down, finish(). It counts only from finish() on.
bool start(const std::string& name);
bool row(int y, int w, const uint16_t* pixels);
bool finish();

}  // namespace covers
