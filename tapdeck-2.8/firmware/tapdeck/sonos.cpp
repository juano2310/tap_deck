#include "sonos.h"

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>

#include "http.h"
#include "text.h"

namespace sonos {

namespace {

const char* AVT = "AVTransport";
const char* AVT_PATH = "/MediaRenderer/AVTransport/Control";
const char* INSTANCE = "<InstanceID>0</InstanceID>";

// Sends one SOAP action. Returns the HTTP status (200 = done), -1 if unreachable.
// With `reply`, the body is stored (up to cap bytes); with `http`, the caller reads it.
int soap(const std::string& ip, const char* path, const char* service, const char* action,
         const std::string& args, std::string* reply = nullptr, size_t cap = 6000, Http* http = nullptr) {
  std::string body =
      "<?xml version=\"1.0\" encoding=\"utf-8\"?>"
      "<s:Envelope xmlns:s=\"http://schemas.xmlsoap.org/soap/envelope/\" "
      "s:encodingStyle=\"http://schemas.xmlsoap.org/soap/encoding/\"><s:Body><u:";
  body += action;
  body += " xmlns:u=\"urn:schemas-upnp-org:service:";
  body += service;
  body += ":1\">";
  body += args;
  body += "</u:";
  body += action;
  body += "></s:Body></s:Envelope>";
  std::string headers = "Content-Type: text/xml; charset=\"utf-8\"\r\nSOAPACTION: \"urn:schemas-upnp-org:service:";
  headers += service;
  headers += ":1#";
  headers += action;
  headers += "\"\r\n";
  Http local;
  Http& h = http ? *http : local;
  int status = h.request(ip, 1400, "POST", path, headers.c_str(), body);
  if (status < 0) return -1;
  if (reply) *reply = h.readAll(cap);
  return status;
}

}  // namespace

bool discover(std::string& ip) {
  static const char search[] =
      "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1900\r\nMAN: \"ssdp:discover\"\r\nMX: 1\r\n"
      "ST: urn:schemas-upnp-org:device:ZonePlayer:1\r\n\r\n";
  WiFiUDP udp;
  if (!udp.begin(1901)) return false;
  bool found = false;
  for (int attempt = 0; attempt < 3 && !found; attempt++) {
    udp.beginPacket(IPAddress(239, 255, 255, 250), 1900);
    udp.write((const uint8_t*)search, sizeof(search) - 1);
    udp.endPacket();
    uint32_t start = millis();
    while (millis() - start < 1200 && !found) {
      int n = udp.parsePacket();
      if (n <= 0) { delay(10); continue; }
      char buf[700];
      int len = udp.read(buf, sizeof(buf) - 1);
      if (len <= 0) continue;
      buf[len] = 0;
      std::string r(buf);
      if (r.find("ZonePlayer") == std::string::npos && r.find("Sonos") == std::string::npos) continue;
      ip = udp.remoteIP().toString().c_str();
      found = true;
    }
  }
  udp.stop();
  return found;
}

bool rooms(const std::string& ip, std::vector<Room>& out) {
  Http h;
  int status = soap(ip, "/ZoneGroupTopology/Control", "ZoneGroupTopology", "GetZoneGroupState", "", nullptr, 0, &h);
  if (status != 200) return false;
  TopologyParser p;
  uint8_t buf[256];
  size_t n;
  while ((n = h.read(buf, sizeof(buf))) > 0) p.feed((const char*)buf, n);
  if (!h.complete()) return false;        // cut off on the way: the rooms after the cut would be missing
  out = p.finish();
  return !out.empty();
}

namespace {

int transport(const std::string& ip) {
  std::string reply, state;
  if (soap(ip, AVT_PATH, AVT, "GetTransportInfo", INSTANCE, &reply, 2000) != 200) return -1;
  if (!text::xmlTag(reply, "CurrentTransportState", state)) return -1;
  int s = transportState(state);
  return s < 0 ? 0 : s;
}

bool nowPlaying(const std::string& ip, Track& t) {
  std::string reply, v, meta, uri;
  if (soap(ip, AVT_PATH, AVT, "GetPositionInfo", INSTANCE, &reply, 8000) != 200) return false;
  t = Track();
  if (text::xmlTag(reply, "Track", v)) t.number = atoi(v.c_str());
  if (text::xmlTag(reply, "TrackDuration", v)) { int s = text::hmsToSeconds(v); if (s > 0) t.duration = s; }
  if (text::xmlTag(reply, "RelTime", v)) { int s = text::hmsToSeconds(v); if (s > 0) t.position = s; }
  if (text::xmlTag(reply, "TrackURI", v)) uri = text::xmlUnescape(v);
  if (text::xmlTag(reply, "TrackMetaData", meta)) meta = text::xmlUnescape(meta);
  readTrack(meta, uri, t);
  return true;
}

}  // namespace

bool group(const std::string& ip, std::string& id) {
  std::string reply;
  return soap(ip, "/ZoneGroupTopology/Control", "ZoneGroupTopology", "GetZoneGroupAttributes", "", &reply, 2000) == 200 &&
         text::xmlTag(reply, "CurrentZoneGroupID", id) && !id.empty();
}

int status(const std::string& ip, Track& t, bool ask) {
  // The last answer. Only the network task calls this. A speaker closes the connection after
  // every reply, whatever it is asked, so each request is a new one: the fewer the better.
  static std::string lastIp;
  static int lastState = -1, lastPosition = -1;
  int state = -1;
  if (nowPlaying(ip, t)) {
    bool goesOn = lastState == 1 && ip == lastIp && t.position != lastPosition;
    state = goesOn && !ask ? 1 : transport(ip);
  }
  lastIp = ip;
  lastState = state;
  lastPosition = t.position;
  return state;
}

namespace {

const char* EVENTS = "/MediaRenderer/AVTransport/Event";
const uint16_t EVENT_PORT = 3400;            // where the speaker sends them
WiFiServer listener(EVENT_PORT, 3);
std::string eventIp, eventMe, eventId;       // who is subscribed to, from which address, under which name
uint32_t eventAt = 0, eventNext = 0;         // when it was last confirmed; when to try again
uint32_t eventWait = 2000;

void unsubscribe() {
  if (eventId.empty()) return;
  Http h;
  h.request(eventIp, 1400, "UNSUBSCRIBE", EVENTS, ("SID: " + eventId + "\r\n").c_str(), "", 1500);
  eventId.clear();
}

}  // namespace

bool keepEvents(const std::string& ip, const std::string& me) {
  static bool listening = false;
  if (ip != eventIp || me != eventMe) {
    if (me == eventMe) unsubscribe();        // another room. After a change of address the old one ends by itself
    eventId.clear();
    eventIp = ip;
    eventMe = me;
    eventNext = millis();
    eventWait = 2000;
  }
  bool have = !eventId.empty();
  if (have && millis() - eventAt < 600000) return true;       // it lasts half an hour: renewed every ten minutes
  if ((int32_t)(millis() - eventNext) < 0) return have;
  if (!listening) { listener.begin(); listening = true; }
  Http h;
  std::string headers = have ? "SID: " + eventId + "\r\n"
                             : "CALLBACK: <http://" + me + ":" + std::to_string(EVENT_PORT) + "/event>\r\nNT: upnp:event\r\n";
  headers += "TIMEOUT: Second-1800\r\n";
  int status = h.request(ip, 1400, "SUBSCRIBE", EVENTS, headers.c_str(), "", 3000);
  if (status == 200 && !h.sid().empty()) {
    eventId = h.sid();
    eventAt = millis();
    eventWait = 2000;
  } else {
    if (status > 0) eventId.clear();         // the speaker does not know it any more
    if (eventWait < 60000) eventWait *= 2;
  }
  eventNext = millis() + eventWait;
  Serial.printf("[events] %s: http %d\n", have ? "renewed" : "subscribed", status);
  return !eventId.empty();
}

void dropEvents() {
  eventId.clear();
  eventNext = millis();
}

bool eventWaits() { return listener.hasClient(); }

bool nextEvent(Event& e) {
  WiFiClient c = listener.accept();
  if (!c) return false;
  Http h;
  std::string method = h.receive(c, 1500);
  if (method != "NOTIFY" || eventId.empty() || h.sid() != eventId) {     // of a room left behind: the speaker stops sending
    h.answer("412 Precondition Failed");
    return false;
  }
  EventParser p;
  uint8_t buf[256];
  size_t n;
  while ((n = h.read(buf, sizeof(buf))) > 0) p.feed((const char*)buf, n);
  bool whole = h.complete();
  h.answer("200 OK");
  if (whole) e = p.finish();
  return whole;
}

bool queue(const std::string& ip, int from, int count, std::vector<Track>& out, int& total) {
  out.clear();
  total = -1;
  std::string args = "<ObjectID>Q:0</ObjectID><BrowseFlag>BrowseDirectChildren</BrowseFlag>"
                     "<Filter>dc:title,dc:creator,upnp:album,upnp:albumArtURI</Filter><StartingIndex>" +
                     std::to_string(from - 1) + "</StartingIndex><RequestedCount>" + std::to_string(count) +
                     "</RequestedCount><SortCriteria></SortCriteria>";
  std::string list;
  {
    std::string reply;
    if (soap(ip, "/MediaServer/ContentDirectory/Control", "ContentDirectory", "Browse", args, &reply, 2000 + 1500 * count) != 200) return false;
    if (!text::xmlTag(reply, "Result", list)) return false;
    std::string v;
    if (text::xmlTag(reply, "TotalMatches", v)) total = atoi(v.c_str());
  }
  list = text::xmlUnescape(list);
  std::string item, uri, length;
  for (size_t at = 0; text::xmlTag(list, "item", item, at); ) {
    if (!text::xmlTag(item, "res", uri)) uri.clear();
    Track t;
    readTrack(item, text::xmlUnescape(uri), t);
    t.number = from + (int)out.size();
    size_t res = item.find("<res ");
    if (res != std::string::npos && text::xmlAttr(item.substr(res, item.find('>', res) - res), "duration", length)) {
      int s = text::hmsToSeconds(length);
      if (s > 0) t.duration = s;
    }
    out.push_back(t);
    at = list.find("</item>", at);
    if (at == std::string::npos) break;
    at += 7;
  }
  return true;
}

bool toSong(const std::string& ip, int place, bool (*meanwhile)()) {
  Http h;
  h.waitWhile(meanwhile);
  std::string args = std::string(INSTANCE) + "<Unit>TRACK_NR</Unit><Target>" + std::to_string(place) + "</Target>";
  return soap(ip, AVT_PATH, AVT, "Seek", args, nullptr, 0, &h) == 200;
}

bool sourceName(const std::string& ip, Source source, std::string& name, std::string& icon) {
  std::string reply, v;
  name.clear();
  icon.clear();
  if (source == LINE_IN) {
    if (soap(ip, "/AudioIn/Control", "AudioIn", "GetAudioInputAttributes", "", &reply, 2000) != 200) return false;
    if (text::xmlTag(reply, "CurrentName", v)) name = text::xmlUnescape(v);
    if (text::xmlTag(reply, "CurrentIcon", v)) icon = text::xmlUnescape(v);
  } else if (source == RADIO) {
    if (soap(ip, AVT_PATH, AVT, "GetMediaInfo", INSTANCE, &reply, 6000) != 200) return false;
    if (text::xmlTag(reply, "CurrentURIMetaData", v) && text::xmlTag(text::xmlUnescape(v), "dc:title", v)) name = text::xmlUnescape(v);
  }
  return true;
}

bool command(const std::string& ip, const char* action) {
  std::string args = INSTANCE;
  if (strcmp(action, "Play") == 0) args += "<Speed>1</Speed>";
  int status = soap(ip, AVT_PATH, AVT, action, args);
  if (status > 0 && status != 200 && strcmp(action, "Pause") == 0) status = soap(ip, AVT_PATH, AVT, "Stop", INSTANCE);
  return status == 200;
}

bool shuffle(const std::string& ip, bool on, bool& changed) {
  std::string reply, mode;
  changed = false;
  if (soap(ip, AVT_PATH, AVT, "GetTransportSettings", INSTANCE, &reply, 2000) != 200) return false;
  if (!text::xmlTag(reply, "PlayMode", mode)) return false;
  const char* wanted = playMode(mode, on);
  if (mode == wanted) return true;
  changed = soap(ip, AVT_PATH, AVT, "SetPlayMode", std::string(INSTANCE) + "<NewPlayMode>" + wanted + "</NewPlayMode>") == 200;
  return changed;
}

namespace {

// Has the speaker note how loud each room of the group is, so that they keep those proportions.
int volumeRequest(const std::string& ip, const char* action, const std::string& args, bool note, std::string* reply) {
  const char* SERVICE = "GroupRenderingControl";
  const char* PATH = "/MediaRenderer/GroupRenderingControl/Control";
  if (note) soap(ip, PATH, SERVICE, "SnapshotGroupVolume", INSTANCE);
  return soap(ip, PATH, SERVICE, action, INSTANCE + args, reply, 2000);
}

}  // namespace

bool turnVolume(const std::string& ip, int change, bool first, int& volume) {
  std::string reply, v;
  std::string args = "<Adjustment>" + std::to_string(change) + "</Adjustment>";
  if (volumeRequest(ip, "SetRelativeGroupVolume", args, first, &reply) != 200) return false;
  if (!text::xmlTag(reply, "NewVolume", v)) return false;
  volume = atoi(v.c_str());
  return true;
}

bool setVolume(const std::string& ip, int volume, bool first) {
  std::string reply, args = "<DesiredVolume>" + std::to_string(volume) + "</DesiredVolume>";
  return volumeRequest(ip, "SetGroupVolume", args, first, &reply) == 200;
}

bool groupVolume(const std::string& ip, int& volume) {
  std::string reply, v;
  if (volumeRequest(ip, "GetGroupVolume", "", true, &reply) != 200) return false;
  if (!text::xmlTag(reply, "CurrentVolume", v)) return false;
  volume = atoi(v.c_str());
  return true;
}

PlayResult play(const Room& room, const sharelink::Item& item, bool mixed, int& preferred) {
  const std::string& ip = room.coordinatorIp;
  int status = soap(ip, AVT_PATH, AVT, "RemoveAllTracksFromQueue", INSTANCE);
  if (status < 0) return PLAY_UNREACHABLE;

  int numbers[3], n = 0, list[2];
  int count = sharelink::serviceNumbers(item.service, list);
  if (preferred) numbers[n++] = preferred;
  for (int i = 0; i < count; i++)
    if (list[i] != preferred) numbers[n++] = list[i];

  std::string uri = text::xmlEscape(sharelink::enqueueUri(item));
  bool queued = false;
  for (int i = 0; i < n && !queued; i++) {
    std::string args = INSTANCE;
    args += "<EnqueuedURI>" + uri + "</EnqueuedURI><EnqueuedURIMetaData>" +
            text::xmlEscape(sharelink::metadata(item, numbers[i])) +
            "</EnqueuedURIMetaData><DesiredFirstTrackNumberEnqueued>0</DesiredFirstTrackNumberEnqueued>"
            "<EnqueueAsNext>0</EnqueueAsNext>";
    status = soap(ip, AVT_PATH, AVT, "AddURIToQueue", args);
    if (status < 0) return PLAY_UNREACHABLE;
    if (status == 200) { queued = true; preferred = numbers[i]; }
  }
  if (!queued) return PLAY_REFUSED;

  std::string args = INSTANCE;
  args += "<CurrentURI>x-rincon-queue:" + room.coordinatorUuid + "#0</CurrentURI><CurrentURIMetaData></CurrentURIMetaData>";
  if (soap(ip, AVT_PATH, AVT, "SetAVTransportURI", args) != 200) return PLAY_REFUSED;
  soap(ip, AVT_PATH, AVT, "SetPlayMode", std::string(INSTANCE) + "<NewPlayMode>" + playMode("NORMAL", mixed) + "</NewPlayMode>");
  soap(ip, AVT_PATH, AVT, "Seek", std::string(INSTANCE) + "<Unit>TRACK_NR</Unit><Target>1</Target>");
  return command(ip, "Play") ? PLAY_OK : PLAY_REFUSED;
}

}  // namespace sonos
