#include "http.h"

#include <ctype.h>

int Http::byte() {
  uint32_t start = millis();
  while (!c_.available()) {
    if (!c_.connected() || millis() - start > timeout_) return -1;
    delay(1);
  }
  return c_.read();
}

bool Http::line(std::string& out) {
  out.clear();
  for (;;) {
    int b = byte();
    if (b < 0) return false;
    if (b == '\n') return true;
    if (b != '\r' && out.size() < 512) out += (char)b;
  }
}

int Http::request(const std::string& host, uint16_t port, const char* method, const std::string& path,
                  const char* headers, const std::string& body, uint32_t timeoutMs) {
  timeout_ = timeoutMs;
  remaining_ = -1; chunked_ = false; done_ = false; chunkLeft_ = 0;
  c_.stop();
  IPAddress ip;
  if (!ip.fromString(host.c_str())) return -1;
  if (!c_.connect(ip, port, (int32_t)timeoutMs)) return -1;
  c_.setNoDelay(true);
  std::string head = std::string(method) + " " + path + " HTTP/1.1\r\nHost: " + host + ":" + std::to_string(port) +
                     "\r\nConnection: close\r\nUser-Agent: TapDeck\r\n" + headers;
  if (!body.empty() || method[0] == 'P') head += "Content-Length: " + std::to_string(body.size()) + "\r\n";
  head += "\r\n";
  c_.write((const uint8_t*)head.data(), head.size());
  if (!body.empty()) c_.write((const uint8_t*)body.data(), body.size());

  std::string l;
  if (!line(l) || l.size() < 12) return -1;
  int status = atoi(l.c_str() + 9);
  while (line(l) && !l.empty()) {
    for (char& ch : l) ch = (char)tolower((unsigned char)ch);
    if (l.compare(0, 15, "content-length:") == 0) remaining_ = atol(l.c_str() + 15);
    else if (l.compare(0, 18, "transfer-encoding:") == 0 && l.find("chunked") != std::string::npos) chunked_ = true;
  }
  if (chunked_) remaining_ = -1;
  return status;
}

size_t Http::rawRead(uint8_t* buf, size_t n) {
  size_t got = 0;
  while (got < n) {
    int avail = c_.available();
    if (avail > 0) {
      size_t take = n - got;
      if ((size_t)avail < take) take = avail;
      int r = buf ? c_.read(buf + got, take) : 0;
      if (!buf) { for (size_t i = 0; i < take; i++) c_.read(); r = (int)take; }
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
      if (chunkLeft_ <= 0) { done_ = true; return 0; }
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
  if (remaining_ > 0) remaining_ -= r;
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

std::string Http::readAll(size_t cap) {
  std::string out;
  uint8_t buf[256];
  size_t r;
  while ((r = read(buf, sizeof(buf))) > 0) {
    if (out.size() < cap) out.append((const char*)buf, r);
  }
  return out;
}
