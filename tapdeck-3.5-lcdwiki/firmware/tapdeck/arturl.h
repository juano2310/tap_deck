// Album covers on the internet: how to ask a service's picture server for one in a size and a
// form the device can draw. Plain C++, also built on the host for tests.
#pragma once
#include <string>

namespace arturl {

// True when the speaker named a whole address on the internet, not a path on itself.
bool isWeb(const std::string& where);

// The address to ask for a cover that fills `size` pixels. The picture servers make any size on
// request, so there is no need to load 600 or 3000 pixels to show 192. Attempt 0 is the first
// address to try. The next ones ask in another way, for a file that came in a form that cannot
// be drawn (see art.h); the last is the address as the speaker gave it. Empty when there is
// nothing left to try.
std::string sized(const std::string& url, int size, int attempt);

}  // namespace arturl
