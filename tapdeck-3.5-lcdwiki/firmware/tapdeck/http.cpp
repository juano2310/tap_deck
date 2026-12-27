#include "http.h"

#include <ctype.h>

#include <new>

#include "text.h"

int Http::byte() {
  uint32_t start = millis(), asked = start;
  while (!c_->available()) {
    if (!c_->connected() || millis() - start > timeout_) return -1;
    if (wanted_ && millis() - asked >= 20) {
      if (!wanted_()) return -1;
      asked = millis();
    }
    delay(1);
  }
  return c_->read();
}

bool Http::line(std::string& out) {
  out.clear();
  for (;;) {
    int b = byte();
    if (b < 0) return false;
    if (b == '\n') return true;
    if (b != '\r' && out.size() < 1024) out += (char)b;
  }
}

void Http::close() {
  plain_.stop();
  if (tls_) {
    tls_->stop();
    delete tls_;
    tls_ = nullptr;
  }
  c_ = &plain_;
  host_.clear();
}

bool Http::open(const std::string& host, uint16_t port, bool secure, uint32_t timeoutMs) {
  close();
  if (secure) {
    tls_ = new (std::nothrow) WiFiClientSecure();
    if (!tls_) return false;
    tls_->setInsecure();                                   // see get() in http.h
    tls_->setHandshakeTimeout(timeoutMs / 1000 + 1);       // in seconds
    c_ = tls_;
    if (!tls_->connect(host.c_str(), port, (int32_t)timeoutMs)) { close(); return false; }
  } else {
    IPAddress ip;                                          // a speaker is named by its number, a server by its name
    bool ok = ip.fromString(host.c_str()) ? plain_.connect(ip, port, (int32_t)timeoutMs)
                                           : plain_.connect(host.c_str(), port, (int32_t)timeoutMs);
    if (!ok) return false;
    plain_.setNoDelay(true);
  }
  host_ = host;
  port_ = port;
  secure_ = secure;
  return true;
}

int Http::request(const std::string& host, uint16_t port, const char* method, const std::string& path,
                  const char* headers, const std::string& body, uint32_t timeoutMs) {
  return send(host, port, false, method, path, headers, body, timeoutMs);
}

int Http::send(const std::string& host, uint16_t port, bool secure, const char* method, const std::string& path,
               const char* headers, const std::string& body, uint32_t timeoutMs) {
  timeout_ = timeoutMs;
  bool reuse = keep_ && !chunked_ && remaining_ == 0 && host == host_ && port == port_ && secure == secure_ && c_->connected();
  std::string name = host;
  if (port != (secure ? 443 : 80)) name += ":" + std::to_string(port);    // the usual port goes without saying
  std::string head = std::string(method) + " " + path + " HTTP/1.1\r\nHost: " + name +
                     "\r\nConnection: " + (keep_ ? "keep-alive" : "close") + "\r\nUser-Agent: TapDeck\r\n" + headers;
  if (!body.empty() || method[0] == 'P') head += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  head += "\r\n";
  head += body;                          // in one piece: one packet to a speaker, not two
  for (;;) {
    if (!reuse && !open(host, port, secure, timeoutMs)) return -1;
    c_->write((const uint8_t*)head.data(), head.size());
    int status = replyHead();
    if (status >= 0 || !reuse) return status;
    reuse = false;                       // the other side had closed it meanwhile: once more, on a new one
  }
}

int Http::get(const std::string& url, uint32_t timeoutMs) {
  std::string at = url;
  for (int hop = 0; hop < 4; hop++) {
    text::Url u;
    if (!text::splitUrl(at, u)) return -1;
    int status = send(u.host, u.port, u.secure, "GET", u.path, "Accept: image/jpeg, */*\r\n", "", timeoutMs);
    bool moved = status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
    if (!moved || location_.empty()) return status;
    // It is somewhere else: at an address of its own, or at a path on the same host.
    if (location_[0] == '/') at = at.substr(0, at.find('/', at.find("://") + 3)) + location_;
    else at = location_;
  }
  return -1;                             // sent round in circles
}

int Http::upgrade(const std::string& host, uint16_t port, const std::string& path, uint32_t timeoutMs) {
  timeout_ = timeoutMs;
  if (!open(host, port, false, timeoutMs)) return -1;
  // The key only shows that the other side knows what a WebSocket is. Any 16 bytes will do.
  std::string head = "GET " + path + " HTTP/1.1\r\nHost: " + host + ":" + std::to_string(port) +
                     "\r\nConnection: Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Version: 13\r\n"
                     "Sec-WebSocket-Key: VGFwRGVja1RhcERlY2shIQ==\r\nUser-Agent: TapDeck\r\n\r\n";
  int status = write((const uint8_t*)head.data(), head.size()) ? replyHead() : -1;
  if (status != 101) close();
  return status;
}

size_t Http::take(uint8_t* buf, size_t n) {
  size_t got = 0;
  while (got < n) {
    size_t r = rawRead(buf + got, n - got);
    if (!r) break;
    got += r;
  }
  return got;
}

int Http::replyHead() {
  remaining_ = -1; chunked_ = false; done_ = false; whole_ = false; chunkLeft_ = 0;
  location_.clear();
  sid_.clear();
  std::string l;
  if (!line(l) || l.size() < 12) return -1;
  int status = atoi(l.c_str() + 9);
  headers();
  return status;
}

std::string Http::receive(const WiFiClient& from, uint32_t timeoutMs) {
  close();
  plain_ = from;
  timeout_ = timeoutMs;
  remaining_ = 0; chunked_ = false; done_ = false; whole_ = false; chunkLeft_ = 0;    // no length given: no body
  sid_.clear();
  std::string l;
  if (!line(l)) return std::string();
  size_t space = l.find(' ');
  if (space == std::string::npos) return std::string();
  headers();
  return l.substr(0, space);
}

void Http::answer(const char* status) {
  std::string head = std::string("HTTP/1.1 ") + status + "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
  c_->write((const uint8_t*)head.data(), head.size());
  close();
}

void Http::headers() {
  std::string l;
  while (line(l) && !l.empty()) {
    size_t colon = l.find(':');
    if (colon == std::string::npos) continue;
    std::string name = l.substr(0, colon);
    for (char& ch : name) ch = (char)tolower((unsigned char)ch);
    size_t v = colon + 1;
    while (v < l.size() && l[v] == ' ') v++;
    if (name == "content-length") remaining_ = atol(l.c_str() + v);
    else if (name == "sid") sid_ = l.substr(v);
    else if (name == "location") location_ = l.substr(v);      // as it is: capitals count in an address
    else if (name == "transfer-encoding") {
      std::string how = l.substr(v);
      for (char& ch : how) ch = (char)tolower((unsigned char)ch);
      if (how.find("chunked") != std::string::npos) chunked_ = true;
    }
  }
  if (chunked_) remaining_ = -1;
  whole_ = remaining_ == 0;              // a reply without a body is whole as it is
}

size_t Http::rawRead(uint8_t* buf, size_t n) {
  size_t got = 0;
  while (got < n) {
    int avail = c_->available();
    if (avail > 0) {
      size_t take = n - got;
      if ((size_t)avail < take) take = avail;
      int r = buf ? c_->read(buf + got, take) : 0;
      if (!buf) { for (size_t i = 0; i < take; i++) c_->read(); r = (int)take; }
      if (r <= 0) break;
      got += r;
      continue;
    }
    if (got) break;                      // return what there is
    int b = byte();                      // wait for more
    if (b < 0) break;
    if (buf) buf[got] = (uint8_t)b;
    got++;
  }
  return got;
}

size_t Http::read(uint8_t* buf, size_t n) {
  if (done_ || n == 0) return 0;
  if (chunked_) {
    if (chunkLeft_ == 0) {
      std::string l;
      if (!line(l)) { done_ = true; return 0; }
      if (l.empty() && !line(l)) { done_ = true; return 0; }   // CRLF after the previous chunk
      chunkLeft_ = strtol(l.c_str(), nullptr, 16);
      if (chunkLeft_ <= 0) { done_ = true; whole_ = l[0] == '0'; return 0; }   // the closing chunk has size 0
    }
    if ((long)n > chunkLeft_) n = chunkLeft_;
    size_t r = rawRead(buf, n);
    chunkLeft_ -= r;
    if (r == 0) done_ = true;
    return r;
  }
  if (remaining_ == 0) { done_ = true; return 0; }
  if (remaining_ > 0 && (long)n > remaining_) n = remaining_;
  size_t r = rawRead(buf, n);
  if (remaining_ > 0) {
    remaining_ -= r;
    if (remaining_ == 0) whole_ = true;
  } else if (r == 0) {
    whole_ = !c_->connected();           // no length was given: the body ends where the other side closes
  }
  if (r == 0) done_ = true;
  return r;
}

size_t Http::skip(size_t n) {
  size_t total = 0;
  while (total < n) {
    size_t r = read(nullptr, n - total);
    if (!r) break;
    total += r;
  }
  return total;
}

void Http::finish() {
  if (!chunked_ && remaining_ > 0 && remaining_ <= 65536) skip((size_t)remaining_);
  if (chunked_ || remaining_ != 0) close();
}

std::string Http::readAll(size_t cap) {
  std::string out;
  uint8_t buf[256];
  size_t r;
  // The speaker says how long the reply is: take that much memory once. A text that grows by
  // itself doubles its memory each time, and needs the old and the new piece while it does.
  if (remaining_ > 0) out.reserve((size_t)remaining_ < cap ? (size_t)remaining_ : cap + sizeof(buf));
  while ((r = read(buf, sizeof(buf))) > 0) {
    if (out.size() < cap) out.append((const char*)buf, r);
  }
  return out;
}
