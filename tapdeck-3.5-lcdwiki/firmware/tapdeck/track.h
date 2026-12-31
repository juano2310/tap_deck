// What a speaker says about the track it plays, in an answer or in an event it sends by itself.
// Plain C++, also built on the host for tests.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string>

namespace sonos {

// What a room plays from. The songs of a queue have names, covers and a place in it. The others are
// just on: there is nothing to skip to, and the speaker says little about them.
enum Source : uint8_t { QUEUE, LINE_IN, TV, RADIO };
const char* sourceLabel(Source s);          // "Line-in"; empty for the queue

// Stands in the cover's place. The order is that of the drawings in assets/icons/icons.py.
enum class Icon : uint8_t { NONE, AMP, TURNTABLE, DISC, TV, RADIO, COMPUTER, PHONE };

struct Track {
  std::string title, artist, album;
  // Where the cover is: a path on the speaker (/getaa?...), or a whole address on the internet.
  std::string artPath;
  int duration = 0, position = 0, number = 0;   // seconds, seconds, place in the queue
  bool follows = false;     // this speaker plays what another one tells it to: it was grouped
  Source source = QUEUE;
  std::string sourceUri;    // the address of what plays, unless it is from the queue
  Icon icon = Icon::NONE;   // for what often has no cover
};

// Fills in the names and the cover from the description of a track (DIDL-Lite) and its address.
void readTrack(const std::string& didl, const std::string& uri, Track& t);
// Adds what has to be asked for apart, once readTrack() is done: the name of a line-in or a radio
// station, the room the line-in or the TV is in, and Sonos's name for the icon that was chosen for
// the line-in ("Turntable"). Any of them may be empty.
void nameTrack(Track& t, const std::string& name, const std::string& room, const std::string& icon);
// "PLAYING" -> 1. The numbers are those of status() in sonos.h; -1 when it is none of them.
int transportState(const std::string& name);

// How the queue is played: once through, over and over, one song again and again, or in mixed order. Or
// the music is not from it: a phone sends it, or it is a line-in.
enum Order : uint8_t { ORDER_UNKNOWN, ONCE, ROUND, ONE, MIXED, NOT_QUEUED };
inline bool inOrder(Order o) { return o == ONCE || o == ROUND || o == ONE; }     // the next song is the next in the queue
// The speaker's name for playing in mixed order, or not, which leaves alone whether it repeats: that is
// part of the same name. `mode` is how it plays now.
const char* playMode(const std::string& mode, bool mixed);

struct Event {
  int transport = -1;       // -1: not in this event
  bool hasQueue = false;    // it says what the room plays from
  Order order = ORDER_UNKNOWN;
  int songs = 0;            // in the queue
  bool hasTrack = false;
  Track track;              // without the position, which events leave out
  std::string from;         // the address of the album or playlist it was queued with, or its own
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
  std::string entity_, tag_, uri_, nextUri_, meta_, nextMeta_, with_, source_;
  bool inEntity_ = false, inTag_ = false, skip_ = false, named_ = false;
};

}  // namespace sonos
