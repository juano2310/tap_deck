#include "track.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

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

static bool starts(const std::string& s, const char* with) { return s.rfind(with, 0) == 0; }

static std::string trim(const std::string& s) {
  size_t a = s.find_first_not_of(" \t\r\n");
  return a == std::string::npos ? std::string() : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

static Source sourceOf(const std::string& uri) {
  if (starts(uri, "x-rincon-stream:")) return LINE_IN;
  if (starts(uri, "x-sonos-htastream:")) return TV;
  // With the colon: x-sonosapi-hls-static is a song in a queue.
  for (const char* p : {"x-rincon-mp3radio:", "x-sonosapi-stream:", "x-sonosapi-hls:", "hls-radio:", "aac:"})
    if (starts(uri, p)) return RADIO;
  return QUEUE;
}

const char* sourceLabel(Source s) { return s == LINE_IN ? "Line-in" : s == TV ? "TV" : s == RADIO ? "Radio" : ""; }

// What to call music that comes from a phone or a station without a title.
static const char* streamLabel(const std::string& uri) {
  if (starts(uri, "x-sonosapi-radio:")) return "Radio";
  if (!starts(uri, "x-sonos-vli:")) return "";
  if (uri.find(",airplay:") != std::string::npos) return "AirPlay";
  if (uri.find(",spotify:") != std::string::npos) return "Spotify";
  if (uri.find("bluetooth") != std::string::npos) return "Bluetooth";
  return "Streaming";
}

// The song a radio station says it plays: "Artist - Title", or "TYPE=SNG|TITLE ...|ARTIST ...|ALBUM ...".
static void readStation(const std::string& says, const std::string& uri, Track& t) {
  if (says.find("TYPE=") != std::string::npos) {
    t.title.clear();
    for (size_t at = 0; at < says.size();) {
      size_t end = says.find('|', at);
      if (end == std::string::npos) end = says.size();
      std::string part = says.substr(at, end - at);
      if (starts(part, "TITLE ")) t.title = trim(part.substr(6));
      else if (starts(part, "ARTIST ")) t.artist = trim(part.substr(7));
      at = end + 1;
    }
  } else if (!says.empty() && !starts(says, "ZPSTR_")) {      // ZPSTR_CONNECTING and the like: nothing yet
    size_t dash = says.find(" - ");
    if (dash != std::string::npos) t.artist = trim(says.substr(0, dash));
    t.title = trim(dash == std::string::npos ? says : says.substr(dash + 3));
  } else if (uri.find(t.title) != std::string::npos) {        // the file's name, no title
    t.title.clear();
  }
  t.album.clear();                          // the station goes there: nameTrack()
}

void readTrack(const std::string& didl, const std::string& uri, Track& t) {
  std::string v;
  t.source = sourceOf(uri);
  if (t.source != QUEUE) { t.sourceUri = uri; t.number = 0; }
  // An event calls these " ", an answer nothing at all, and there is no cover.
  if (t.source == LINE_IN || t.source == TV) {
    t.title = sourceLabel(t.source);
    t.icon = t.source == TV ? Icon::TV : Icon::AMP;
    return;
  }
  if (t.source == RADIO) t.icon = Icon::RADIO;
  else if (starts(uri, "x-sonos-vli:")) t.icon = Icon::PHONE;       // AirPlay, Bluetooth and the like
  t.follows = uri.compare(0, 9, "x-rincon:") == 0;
  if (text::xmlTag(didl, "dc:title", v)) t.title = trim(text::xmlUnescape(v));
  if (text::xmlTag(didl, "dc:creator", v)) t.artist = text::xmlUnescape(v);
  if (text::xmlTag(didl, "upnp:album", v)) t.album = text::xmlUnescape(v);
  if (text::xmlTag(didl, "upnp:albumArtURI", v)) t.artPath = text::xmlUnescape(v);
  if (!text::xmlTag(didl, "r:streamContent", v)) v.clear();
  v = trim(text::xmlUnescape(v));
  if (t.source == RADIO) readStation(v, uri, t);
  else if (t.title.empty()) t.title = v;
  if (t.title.empty()) t.title = t.source == RADIO ? sourceLabel(RADIO) : streamLabel(uri);
  // The speaker names the cover as a path on itself, or as a whole address on the internet
  // (it does for Amazon Music). Both are kept as they are: asked for the second kind through
  // /getaa, the speaker says 404. Given neither, it is asked for the cover of what it plays.
  bool web = t.artPath.compare(0, 7, "http://") == 0 || t.artPath.compare(0, 8, "https://") == 0;
  if (!web && (t.artPath.empty() || t.artPath[0] != '/')) {
    t.artPath = uri.empty() || t.icon == Icon::PHONE ? std::string() : "/getaa?s=1&u=" + urlEncode(uri);
  }
}

// The icon for a line-in by what it is called, in the words of the user or of Sonos ("CDPlayer").
static Icon iconFor(const std::string& called) {
  static const struct { const char* word; Icon icon; } known[] = {
      {"turntable", Icon::TURNTABLE}, {"record player", Icon::TURNTABLE}, {"vinyl", Icon::TURNTABLE}, {"phono", Icon::TURNTABLE},
      {"cd", Icon::DISC}, {"dvd", Icon::DISC}, {"disc", Icon::DISC}, {"blu-ray", Icon::DISC},
      {"tv", Icon::TV}, {"television", Icon::TV},
      {"radio", Icon::RADIO}, {"tuner", Icon::RADIO},
      {"computer", Icon::COMPUTER}, {"laptop", Icon::COMPUTER}, {"macbook", Icon::COMPUTER}, {"mac", Icon::COMPUTER}, {"pc", Icon::COMPUTER},
      {"phone", Icon::PHONE}, {"ipod", Icon::PHONE}, {"ipad", Icon::PHONE}, {"tablet", Icon::PHONE}, {"mp3", Icon::PHONE},
      {"bluetooth", Icon::PHONE}, {"chromecast", Icon::PHONE}, {"airport", Icon::PHONE}};
  std::string low;
  for (unsigned char c : called) low += (char)tolower(c);
  auto letter = [&](size_t i) { return i < called.size() && isalpha((unsigned char)called[i]); };
  auto small = [&](size_t i) { return i < called.size() && islower((unsigned char)called[i]); };
  for (const auto& k : known) {
    size_t n = strlen(k.word);
    for (size_t at = low.find(k.word); at != std::string::npos; at = low.find(k.word, at + 1)) {
      bool begins = at == 0 || !letter(at - 1) || (small(at - 1) && !small(at));     // "AppleTV" has TV in it, "microphone" no phone
      if (begins && (n > 3 || !small(at + n))) return k.icon;                        // a short word must be whole: "Machine" is no Mac
    }
  }
  return Icon::NONE;
}

void nameTrack(Track& t, const std::string& given, const std::string& room, const std::string& icon) {
  std::string name = trim(given);
  if (t.source == LINE_IN || t.source == TV) {
    if (!name.empty()) t.title = name;
    t.artist = room;
    if (t.source == LINE_IN) {                // the name says more: the icon is often left as it was
      Icon i = iconFor(name);
      if (i == Icon::NONE) i = iconFor(icon);
      if (i != Icon::NONE) t.icon = i;
    }
  } else if (t.source == RADIO && !name.empty()) {
    if (t.title == sourceLabel(RADIO)) { t.title = name; t.artist = sourceLabel(RADIO); }     // no song is known
    else t.album = name;
  }
}

int transportState(const std::string& name) {
  if (name == "PLAYING") return 1;
  if (name == "PAUSED_PLAYBACK") return 2;
  if (name == "TRANSITIONING") return 3;
  if (name == "STOPPED" || name == "NO_MEDIA_PRESENT") return 0;
  return -1;
}

static Order playOrder(const std::string& mode) {
  if (mode == "NORMAL") return ONCE;
  if (mode == "REPEAT_ALL") return ROUND;
  if (mode == "REPEAT_ONE") return ONE;
  return starts(mode, "SHUFFLE") ? MIXED : ORDER_UNKNOWN;
}

const char* playMode(const std::string& mode, bool mixed) {
  const bool one = mode == "REPEAT_ONE" || mode == "SHUFFLE_REPEAT_ONE";
  const bool round = mode == "REPEAT_ALL" || mode == "SHUFFLE";          // "SHUFFLE" alone starts over at the end
  if (mixed) return one ? "SHUFFLE_REPEAT_ONE" : round ? "SHUFFLE" : "SHUFFLE_NOREPEAT";
  return one ? "REPEAT_ONE" : round ? "REPEAT_ALL" : "NORMAL";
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
                                         "CurrentTrackMetaData", "r:NextTrackURI", "r:NextTrackMetaData", "r:EnqueuedTransportURI",
                                         "CurrentPlayMode", "NumberOfTracks", "AVTransportURI"};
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
  else if (name == "r:EnqueuedTransportURI") with_ = v;
  else if (name == "CurrentPlayMode") event_.order = playOrder(v);
  else if (name == "NumberOfTracks") event_.songs = atoi(v.c_str());
  else if (name == "AVTransportURI") { source_ = v; event_.hasQueue = true; }
  else if (name == "r:NextTrackURI") { nextUri_ = v; event_.hasNext = true; }
  else if (name == "r:NextTrackMetaData") { nextMeta_.swap(v); event_.hasNext = true; }
}

Event EventParser::finish() {
  if (event_.hasQueue && !starts(source_, "x-rincon-queue:")) { event_.order = NOT_QUEUED; event_.songs = 0; }
  if (event_.hasTrack) {
    readTrack(meta_, uri_, event_.track);
    event_.from = with_.empty() ? uri_ : with_;
  }
  if (event_.hasNext) {
    readTrack(nextMeta_, nextUri_, event_.next);
  }
  return event_;
}

}  // namespace sonos
