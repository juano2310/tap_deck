// Reads the list of rooms out of a Sonos GetZoneGroupState reply, one chunk at a time,
// so the whole reply (which can be tens of KB) never has to sit in RAM.
#pragma once
#include <stddef.h>
#include <string>
#include <vector>

namespace sonos {

struct Room {
  std::string uuid;             // RINCON_...
  std::string name;             // as named in the Sonos app
  std::string ip;
  std::string coordinatorUuid;  // the speaker that takes transport commands for this room's group
  std::string coordinatorIp;
};

class TopologyParser {
 public:
  // One piece of memory each for the tag being read and for the list, taken at the start: growing
  // them step by step needs the old and the new piece at once, more than a small board has to spare.
  TopologyParser() { tag_.reserve(MAX_TAG); members_.reserve(16); }
  void feed(const char* data, size_t n);
  std::vector<Room> finish();   // visible rooms, sorted by name

 private:
  void onChar(char c);
  void onTag();
  static constexpr size_t MAX_TAG = 3000;
  struct Member { Room room; bool visible; };
  std::vector<Member> members_;
  std::string entity_, tag_, coordinator_;
  bool inEntity_ = false, inTag_ = false, overflow_ = false;
};

}  // namespace sonos
