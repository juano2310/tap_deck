// The songs of the speaker's queue around the one on the screen, and going from one to the next with
// Next and Previous: the screen goes at once, the speaker follows when the taps stop.
// Plain C++, also built on the host for tests.
#pragma once
#include <stdint.h>

#include <string>
#include <vector>

#include "gfx.h"
#include "track.h"

namespace songs {

// How many are known on each side of the one on the screen: all of most albums, where there is
// memory to spare.
constexpr int REACH = gfx::ROOMY ? 40 : 5;

// Goes by the place in the queue, which starts at 1.
class List {
 public:
  List() {}
  ~List() { clear(); }
  List(const List&) = delete;
  List& operator=(const List&) = delete;
  bool put(int place, const sonos::Track& t);      // without a title: no song is there. False: no memory
  bool asked(int place) const;                     // put() was called for it
  bool get(int place, sonos::Track& t) const;      // false when no song is known there
  bool is(int place, const std::string& title) const;
  void trim(int from, int to, int also);           // forgets what is not from..to, nor `also`
  void clear() { trim(1, 0, 0); }
  bool empty() const { return songs_.empty(); }

 private:
  struct Song { int place, duration; char* text; };      // title, artist, album and cover, one after the other
  const Song* find(int place) const;
  std::vector<Song> songs_;
};

// The place `by` songs on from another one. 0 when the queue has none there. `count`: how many it has,
// 0 when that is not known. `round`: it starts over at its end.
int beside(int place, int by, int count, bool round);

class Skip {
 public:
  static constexpr uint32_t SETTLE = 500;          // ms without a tap after which the speaker is sent there
  static constexpr uint32_t PATIENCE = 8000;       // ms the speaker has to get there

  void go(int place, uint32_t now) { to_ = place; at_ = now; }
  void stop() { to_ = asked_ = 0; }                // something else is to be played
  int place() const { return to_; }                // the one on the screen; 0 when that is the one that plays
  bool due(uint32_t now) const { return to_ && to_ != asked_ && now - at_ >= SETTLE; }
  // The place to send the speaker to now. 0 when it is there: gone back to where one came from, the
  // music just plays on.
  int take(int playing, uint32_t now);
  void refused(int place);                         // the speaker did not go there
  void plays(int place, uint32_t now);             // what it says it plays

 private:
  int to_ = 0;
  int asked_ = 0;                                  // where the speaker was sent, until it says it is there
  uint32_t at_ = 0, askedAt_ = 0;                  // the last tap; when it was sent
};

}  // namespace songs
