// Talks to Sonos speakers on the local network (UPnP/SOAP on port 1400). No cloud, no account.
#pragma once
#include <string>
#include <vector>

#include "sharelink.h"
#include "topology.h"

namespace sonos {

struct Track {
  std::string title, artist, album;
  std::string artPath;        // path on the speaker that serves the cover, e.g. /getaa?...
  int duration = 0, position = 0, number = 0;   // seconds, seconds, place in the queue
};

// Finds any speaker. Returns its IP in `ip`.
bool discover(std::string& ip);
// Rooms as the Sonos app shows them, each with the speaker that controls its group.
// False when the speaker did not give the whole list.
bool rooms(const std::string& ip, std::vector<Room>& out);

// What the room does and what it plays, asked over one connection.
// Returns 0 stopped, 1 playing, 2 paused, 3 changing; -1 when the speaker did not answer.
int status(const std::string& ip, Track& t);
bool command(const std::string& ip, const char* action);     // Play, Pause, Next, Previous

// Replaces the room's queue with the linked album (or playlist, track) and starts it.
// `preferred` is the account number that worked last time for this service, 0 if none;
// on success it holds the one that worked.
enum PlayResult { PLAY_OK = 0, PLAY_REFUSED, PLAY_UNREACHABLE };
PlayResult play(const Room& room, const sharelink::Item& item, int& preferred);

}  // namespace sonos
