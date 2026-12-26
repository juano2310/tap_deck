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

std::string urlEncode(const std::string& s) {
  static const char* hex = "0123456789abcdef";
  std::string o;
  for (unsigned char c : s) {
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char)c;
    else { o += '%'; o += hex[c >> 4]; o += hex[c & 15]; }
  }
  return o;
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

int transport(const std::string& ip, Http& h) {
  std::string reply, state;
  if (soap(ip, AVT_PATH, AVT, "GetTransportInfo", INSTANCE, &reply, 2000, &h) != 200) return -1;
  if (!text::xmlTag(reply, "CurrentTransportState", state)) return -1;
  if (state == "PLAYING") return 1;
  if (state == "PAUSED_PLAYBACK") return 2;
  if (state == "TRANSITIONING") return 3;
  return 0;
}

bool nowPlaying(const std::string& ip, Track& t, Http& h) {
  std::string reply, v, meta, uri;
  if (soap(ip, AVT_PATH, AVT, "GetPositionInfo", INSTANCE, &reply, 8000, &h) != 200) return false;
  t = Track();
  if (text::xmlTag(reply, "Track", v)) t.number = atoi(v.c_str());
  if (text::xmlTag(reply, "TrackDuration", v)) { int s = text::hmsToSeconds(v); if (s > 0) t.duration = s; }
  if (text::xmlTag(reply, "RelTime", v)) { int s = text::hmsToSeconds(v); if (s > 0) t.position = s; }
  if (text::xmlTag(reply, "TrackURI", v)) uri = text::xmlUnescape(v);
  if (text::xmlTag(reply, "TrackMetaData", meta)) {
    meta = text::xmlUnescape(meta);
    if (text::xmlTag(meta, "dc:title", v)) t.title = text::xmlUnescape(v);
    if (text::xmlTag(meta, "dc:creator", v)) t.artist = text::xmlUnescape(v);
    if (text::xmlTag(meta, "upnp:album", v)) t.album = text::xmlUnescape(v);
    if (text::xmlTag(meta, "upnp:albumArtURI", v)) t.artPath = text::xmlUnescape(v);
    if (t.title.empty() && text::xmlTag(meta, "r:streamContent", v)) t.title = text::xmlUnescape(v);
  }
  // Covers hosted elsewhere (https) are fetched through the speaker instead.
  if (t.artPath.empty() || t.artPath[0] != '/') {
    t.artPath = uri.empty() ? std::string() : "/getaa?s=1&u=" + urlEncode(uri);
  }
  return true;
}

}  // namespace

int status(const std::string& ip, Track& t) {
  // One connection, kept open from one call to the next: the speaker is asked every second or
  // two, and a new connection each time is a lot of traffic for nothing. Only the network task
  // calls this.
  static Http h;
  h.keepOpen(true);
  int state = transport(ip, h);
  if (state < 0 || !nowPlaying(ip, t, h)) { h.close(); return -1; }
  return state;
}

bool command(const std::string& ip, const char* action) {
  std::string args = INSTANCE;
  if (strcmp(action, "Play") == 0) args += "<Speed>1</Speed>";
  return soap(ip, AVT_PATH, AVT, action, args) == 200;
}

PlayResult play(const Room& room, const sharelink::Item& item, int& preferred) {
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
  soap(ip, AVT_PATH, AVT, "SetPlayMode", std::string(INSTANCE) + "<NewPlayMode>NORMAL</NewPlayMode>");   // album order
  soap(ip, AVT_PATH, AVT, "Seek", std::string(INSTANCE) + "<Unit>TRACK_NR</Unit><Target>1</Target>");
  return command(ip, "Play") ? PLAY_OK : PLAY_REFUSED;
}

}  // namespace sonos
