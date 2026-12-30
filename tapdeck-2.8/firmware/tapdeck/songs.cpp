#include "songs.h"

#include <stdlib.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include <esp_heap_caps.h>
#endif

namespace songs {

// The usual memory is short on every board, as the radio needs it. Extra memory is taken where there is some.
static char* take(size_t n) {
#ifdef ESP_PLATFORM
  if (gfx::ROOMY) return (char*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
#endif
  return (char*)malloc(n);
}

const List::Song* List::find(int place) const {
  for (const Song& s : songs_)
    if (s.place == place) return &s;
  return nullptr;
}

bool List::put(int place, const sonos::Track& t) {
  char* text = nullptr;
  if (!t.title.empty()) {
    const std::string* parts[] = {&t.title, &t.artist, &t.album, &t.artPath};
    size_t n = 0;
    for (const std::string* p : parts) n += p->size() + 1;
    text = take(n);
    if (!text) return false;
    char* at = text;
    for (const std::string* p : parts) { memcpy(at, p->c_str(), p->size() + 1); at += p->size() + 1; }
  }
  for (Song& s : songs_)
    if (s.place == place) {
      free(s.text);
      s = {place, t.duration, text};
      return true;
    }
  songs_.push_back({place, t.duration, text});
  return true;
}

bool List::asked(int place) const { return find(place) != nullptr; }

bool List::get(int place, sonos::Track& t) const {
  const Song* s = find(place);
  if (!s || !s->text) return false;
  t = sonos::Track();
  const char* at = s->text;
  for (std::string* p : {&t.title, &t.artist, &t.album, &t.artPath}) { *p = at; at += p->size() + 1; }
  t.duration = s->duration;
  t.number = place;
  return true;
}

bool List::is(int place, const std::string& title) const {
  const Song* s = find(place);
  return s && s->text && title == s->text;
}

void List::trim(int from, int to, int also) {
  size_t kept = 0;
  for (Song& s : songs_) {
    if ((s.place >= from && s.place <= to) || (also && s.place == also)) songs_[kept++] = s;
    else free(s.text);
  }
  songs_.resize(kept);
}

int beside(int place, int by, int count, bool round) {
  int to = place + by;
  if (to < 1) return round ? count : 0;
  if (count && to > count) return round ? 1 : 0;
  return to;
}

int Skip::take(int playing, uint32_t now) {
  if (!to_ || to_ == asked_) return 0;
  if (to_ == playing && !asked_) { to_ = 0; return 0; }
  asked_ = to_;
  askedAt_ = now;
  return to_;
}

void Skip::refused(int place) {
  if (to_ == place) to_ = 0;
  if (asked_ == place) asked_ = 0;
}

void Skip::plays(int place, uint32_t now) {
  if (!asked_ || (place != asked_ && now - askedAt_ < PATIENCE)) return;
  if (to_ == asked_) to_ = 0;
  asked_ = 0;
}

}  // namespace songs
