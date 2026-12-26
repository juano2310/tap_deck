#include "track.h"

#include <ctype.h>
#include <stdlib.h>

#include "text.h"

namespace sonos {

static std::string urlEncode(const std::string& s) {
  static const char* hex = "0123456789abcdef";
  std::string o;
  for (unsigned char c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
  }
  return o;
}

void readTrack(const std::string& didl, const std::string& uri, Track& t) {
  std::string v;
  t.follows = uri.compare(0, 9, "x-rincon:") == 0;
  if (text::xmlTag(didl, "dc:title", v)) t.title = text::xmlUnescape(v);
  if (text::xmlTag(didl, "dc:creator", v)) t.artist = text::xmlUnescape(v);
  if (text::xmlTag(didl, "upnp:album", v)) t.album = text::xmlUnescape(v);
  if (text::xmlTag(didl, "upnp:albumArtURI", v)) t.artPath = text::xmlUnescape(v);
  if (t.title.empty() && text::xmlTag(didl, "r:streamContent", v)) t.title = text::xmlUnescape(v);
  // The speaker names the cover as a path on itself, or as a whole address on the internet
  // (it does for Amazon Music). Both are kept as they are: asked for the second kind through
  // /getaa, the speaker says 404. Given neither, it is asked for the cover of what it plays.
  bool web = t.artPath.compare(0, 7, "http://") == 0 || t.artPath.compare(0, 8, "https://") == 0;
  if (!web && (t.artPath.empty() || t.artPath[0] != '/')) {
    t.artPath = uri.empty() ? std::string() : "/getaa?s=1&u=" + urlEncode(uri);
  }
}

int transportState(const std::string& name) {
  if (name == "PLAYING") return 1;
  if (name == "PAUSED_PLAYBACK") return 2;
  if (name == "TRANSITIONING") return 3;
  if (name == "STOPPED" || name == "NO_MEDIA_PRESENT") return 0;
  return -1;
}

// One layer of escapes is taken off on the way in. What is left reads <CurrentTrack val="4"/>,
// with any description in a value still escaped once.
void EventParser::feed(const char* data, size_t n) {
  for (size_t i = 0; i < n; i++) {
    char c = data[i];
    if (inEntity_) {
      entity_ += c;
      if (c == ';' || entity_.size() > 8) {
        inEntity_ = false;
        std::string d = c == ';' ? text::xmlUnescape(entity_) : entity_;
        for (char e : d) onChar(e);
      }
    } else if (c == '&') {
      inEntity_ = true;
      entity_ = "&";
    } else {
      onChar(c);
    }
  }
}

void EventParser::onChar(char c) {
  if (c == '<') { inTag_ = true; skip_ = named_ = false; tag_.clear(); return; }
  if (!inTag_) return;
  if (c == '>') { inTag_ = false; if (!skip_) onTag(); return; }
  if (skip_) return;
  if (c == ' ' && !named_) {              // the name is whole: is it one of those of use?
    static const char* const wanted[] = {"TransportState", "CurrentTrack", "CurrentTrackURI", "CurrentTrackDuration",
                                         "CurrentTrackMetaData", "r:NextTrackURI", "r:NextTrackMetaData"};
    named_ = true;
    skip_ = true;
    for (const char* w : wanted)
      if (tag_ == w) skip_ = false;
    if (skip_) return;
  }
  if (tag_.size() < MAX_TAG) tag_ += c; else skip_ = true;
}

void EventParser::onTag() {
  std::string v;
  if (!text::xmlAttr(tag_, "val", v)) return;
  std::string name = tag_.substr(0, tag_.find(' '));
  if (name.find("MetaData") != std::string::npos) std::string().swap(tag_);     // long: not kept twice
  v = text::xmlUnescape(v);
  if (name == "TransportState") event_.transport = transportState(v);
  else if (name == "CurrentTrack") event_.track.number = atoi(v.c_str());
  else if (name == "CurrentTrackURI") { uri_ = v; event_.hasTrack = true; }
  else if (name == "CurrentTrackDuration") { int s = text::hmsToSeconds(v); if (s > 0) event_.track.duration = s; }
  else if (name == "CurrentTrackMetaData") { meta_.swap(v); event_.hasTrack = true; }
  else if (name == "r:NextTrackURI") { nextUri_ = v; event_.hasNext = true; }
  else if (name == "r:NextTrackMetaData") { nextMeta_.swap(v); event_.hasNext = true; }
}

Event EventParser::finish() {
  if (event_.hasTrack) readTrack(meta_, uri_, event_.track);
  if (event_.hasNext) {
    readTrack(nextMeta_, nextUri_, event_.next);
  }
  return event_;
}

}  // namespace sonos
