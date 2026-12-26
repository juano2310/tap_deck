// Turns a music service share link into what a Sonos speaker needs to queue it.
// Follows the SoCo ShareLink plugin (https://github.com/SoCo/SoCo), which is the reference
// for these undocumented formats.
#pragma once
#include <string>

namespace sharelink {

enum Service { NONE = 0, SPOTIFY, APPLE_MUSIC, TIDAL, DEEZER };

struct Item {
  Service service = NONE;
  std::string kind;     // album, track, playlist, show, episode, song
  std::string id;
  std::string encoded;  // id in the form the speaker wants, e.g. spotify%3aalbum%3a6wiU...
};

bool parse(const std::string& link, Item& out);
const char* serviceName(Service s);
// Sonos account numbers to try for a service, most likely first. Returns how many.
int serviceNumbers(Service s, int out[2]);
std::string enqueueUri(const Item& it);
std::string metadata(const Item& it, int serviceNumber);

}  // namespace sharelink
