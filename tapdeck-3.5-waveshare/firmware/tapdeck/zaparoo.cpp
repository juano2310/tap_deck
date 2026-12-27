#include "zaparoo.h"

#include <Arduino.h>
#include <ESPmDNS.h>
#include <strings.h>

#include "http.h"

namespace zaparoo {

namespace {

const uint32_t QUIET = 20000;           // after this long without a word the MiSTer is asked if it is there
const uint32_t PATIENCE = 15000;        // and this long it may take: it answers nothing while it loads a core

Http line;
bool up = false;
uint32_t heardAt = 0, pingAt = 0;

// The message being read, and the frames it comes in.
zapmsg::Reader reader;
zapmsg::Base64 base64;
uint8_t buf[256];
size_t have = 0, at = 0;
uint32_t left = 0;                      // of this frame, still on the way
bool lastFrame = true;
int first = -1;                         // the picture's first character, read before anybody asked for it

bool lost() {
  line.close();
  up = false;
  have = at = 0;
  left = 0;
  return false;
}

bool send(zapmsg::Opcode opcode, const std::string& payload) {
  if (!up) return false;
  std::string f = zapmsg::frame(opcode, payload, esp_random());
  return line.write((const uint8_t*)f.data(), f.size()) || lost();
}

// Reads the head of the next frame. True when a part of a message follows; false when it was one
// that only keeps the connection going, or when the connection is gone.
bool frameHead() {
  uint8_t h[8];
  if (line.take(h, 2) != 2) return lost();
  heardAt = millis();
  pingAt = 0;
  uint8_t opcode = h[0] & 15;
  bool final = h[0] & 0x80;
  uint32_t n = h[1] & 127;
  if (n == 126) {
    if (line.take(h, 2) != 2) return lost();
    n = (uint32_t)h[0] << 8 | h[1];
  } else if (n == 127) {
    if (line.take(h, 8) != 8 || h[0] || h[1] || h[2] || h[3]) return lost();
    n = (uint32_t)h[4] << 24 | (uint32_t)h[5] << 16 | (uint32_t)h[6] << 8 | h[7];
  }
  if (opcode >= 8) {
    uint8_t body[125];
    if (n > sizeof(body) || line.take(body, n) != n) return lost();
    if (opcode == zapmsg::CLOSE) return lost();
    if (opcode == zapmsg::PING) send(zapmsg::PONG, std::string((const char*)body, n));
    return false;
  }
  left = n;
  lastFrame = final;
  return true;
}

// The next character of the message, -1 at its end.
int character() {
  while (at >= have) {
    if (!up) return -1;
    if (!left) {
      if (lastFrame) return -1;
      frameHead();                      // it goes on in another frame
      continue;
    }
    size_t n = left < sizeof(buf) ? left : sizeof(buf);
    at = 0;
    have = line.take(buf, n);
    if (have != n) { lost(); return -1; }
    left -= n;
    heardAt = millis();
  }
  return buf[at++];
}

}  // namespace

int connect(const std::string& host, uint16_t port) {
  lost();
  std::string to = host;
  if (host.size() > 6 && strcasecmp(host.c_str() + host.size() - 6, ".local") == 0) {      // a name that only the local network knows
    IPAddress ip = MDNS.queryHost(host.substr(0, host.size() - 6).c_str(), 2000);
    if (ip == IPAddress()) return -1;
    to = ip.toString().c_str();
  }
  int status = line.upgrade(to, port, "/api/v0.1", 5000);
  up = status == 101;
  heardAt = millis();
  pingAt = 0;
  return status;
}

bool connected() {
  if (!up) return false;
  if (line.waiting()) return true;
  if (!line.linked()) return lost();
  uint32_t now = millis();
  if (pingAt) return now - pingAt < PATIENCE || lost();
  if (now - heardAt > QUIET) {
    pingAt = now | 1;
    return send(zapmsg::PING, "");
  }
  return true;
}

void close() {
  if (up) send(zapmsg::CLOSE, "");
  lost();
}

uint32_t heard() { return heardAt; }

bool run(const std::string& script) {
  return send(zapmsg::TEXT, zapmsg::request("run", "run", "{\"text\":" + zapmsg::quote(script) + "}"));
}

bool stop() { return send(zapmsg::TEXT, zapmsg::request("stop", "stop")); }

bool askActive() { return send(zapmsg::TEXT, zapmsg::request("active", "media.active")); }

bool askCover(const std::string& mediaId, int size) {
  return send(zapmsg::TEXT, zapmsg::request("cover", "media.image", "{\"mediaId\":" + mediaId + ",\"maxSize\":" + std::to_string(size) + "}"));
}

bool next(zapmsg::Message& m, bool& picture) {
  picture = false;
  if (!up || !line.waiting() || !frameHead()) return false;
  reader.begin();
  int c;
  while ((c = character()) >= 0) {
    if (!reader.feed((char)c)) continue;
    first = c;
    base64 = zapmsg::Base64();
    picture = true;
    m = reader.message();
    return true;
  }
  if (!reader.done()) return false;     // cut off, or not a message
  m = reader.message();
  return true;
}

size_t readPicture(void*, uint8_t* out, size_t n) {
  size_t got = 0;
  while (got < n) {
    int c = first;
    first = -1;
    if (c < 0) {
      c = character();
      if (c < 0 || !reader.feed((char)c)) break;       // the quote that ends it
    }
    int b = base64.feed((char)c);
    if (b < 0) continue;
    if (out) out[got] = (uint8_t)b;
    got++;
  }
  return got;
}

void finishPicture() {
  first = -1;
  while (character() >= 0) {}
}

}  // namespace zaparoo
