// What a speaker says about the track it plays, in an answer or in an event it sends by itself.
// Plain C++, also built on the host for tests.
#pragma once
#include <stddef.h>
#include <string>

namespace sonos {

struct Track {
  std::string title, artist, album;
  // Where the cover is: a path on the speaker (/getaa?...), or a whole address on the internet.
  std::string artPath;
  int duration = 0, position = 0, number = 0;   // seconds, seconds, place in the queue
  bool follows = false;     // this speaker plays what another one tells it to: it was grouped
};

// Fills in the names and the cover from the description of a track (DIDL-Lite) and its address.
void readTrack(const std::string& didl, const std::string& uri, Track& t);
// "PLAYING" -> 1. The numbers are those of status() in sonos.h; -1 when it is none of them.
int transportState(const std::string& name);

struct Event {
  int transport = -1;       // -1: not in this event
  bool hasTrack = false;
  Track track;              // without the position, which events leave out
  bool hasNext = false;
  Track next;               // the one after it; the speaker often leaves out its album
};

// Reads an AVTransport event, one chunk at a time. The state comes escaped twice and is some 6 to
// 10 KB long; only the few values above are kept.
class EventParser {
 public:
  void feed(const char* data, size_t n);
  Event finish();

 private:
  void onChar(char c);
  void onTag();
  static constexpr size_t MAX_TAG = 6000;
  Event event_;
  std::string entity_, tag_, uri_, nextUri_, meta_, nextMeta_;
  bool inEntity_ = false, inTag_ = false, skip_ = false, named_ = false;
};

}  // namespace sonos
