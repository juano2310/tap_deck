// A small HTTP/1.1 client for talking to speakers on the local network. Reads the reply
// as a stream so large bodies never have to fit in RAM.
#pragma once
#include <WiFi.h>
#include <stddef.h>
#include <stdint.h>
#include <string>

class Http {
 public:
  // Sends the request and reads the reply headers. Returns the HTTP status, or -1 when the
  // speaker could not be reached.
  int request(const std::string& host, uint16_t port, const char* method, const std::string& path,
              const char* headers = "", const std::string& body = "", uint32_t timeoutMs = 4000);
  size_t read(uint8_t* buf, size_t n);     // 0 at the end of the body
  size_t skip(size_t n);
  std::string readAll(size_t cap);
  // True once the body was read to its end. False while more is to come, and when it was cut off:
  // the speaker went silent or the connection was lost.
  bool complete() const { return whole_; }
  // The next request goes over the same connection when the reply before it was read to its end.
  void keepOpen(bool keep) { keep_ = keep; }
  void close() { c_.stop(); }
  ~Http() { c_.stop(); }

 private:
  int byte();                              // -1 on timeout or close
  bool line(std::string& out);
  int replyHead();                         // reads the reply headers, returns the status
  size_t rawRead(uint8_t* buf, size_t n);
  WiFiClient c_;
  uint32_t timeout_ = 4000;
  long remaining_ = -1;                    // content-length left, -1 unknown
  bool chunked_ = false, done_ = false, whole_ = false;
  long chunkLeft_ = 0;
  bool keep_ = false;
  std::string host_;
  uint16_t port_ = 0;
};
