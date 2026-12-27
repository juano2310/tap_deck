// A small HTTP/1.1 client. It talks to the speakers on the local network, and fetches album
// covers from the internet. Reads the reply as a stream so large bodies never have to fit in RAM.
#pragma once
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <stddef.h>
#include <stdint.h>
#include <string>

class Http {
 public:
  // Sends the request to a speaker, named by its IP address, and reads the reply headers.
  // Returns the HTTP status, or -1 when the speaker could not be reached.
  int request(const std::string& host, uint16_t port, const char* method, const std::string& path,
              const char* headers = "", const std::string& body = "", uint32_t timeoutMs = 4000);
  // Asks for a whole address, http:// or https://, on any host, and goes on to where a redirect
  // points. Returns the HTTP status, or -1 when the host could not be reached. An https host is
  // not checked against a certificate: this is for album covers, which are public pictures, and
  // the list of certificates would not fit beside everything else.
  int get(const std::string& url, uint32_t timeoutMs = 5000);
  // The other way round: reads the request that came in on a connection to this device, and its
  // headers. Returns the method, "NOTIFY" for a speaker's event; empty when nothing sensible came.
  std::string receive(const WiFiClient& from, uint32_t timeoutMs);
  void answer(const char* status);         // "200 OK", without a body; closes the connection
  const std::string& sid() const { return sid_; }   // the subscription a reply or an event is about
  bool secure() const { return secure_; }  // the last reply came over https
  size_t read(uint8_t* buf, size_t n);     // 0 at the end of the body
  size_t skip(size_t n);
  std::string readAll(size_t cap);
  // Leaves the rest of a body unread in a way that keeps the connection usable: reads a short
  // rest to its end, closes on a long one.
  void finish();
  // True once the body was read to its end. False while more is to come, and when it was cut off:
  // the speaker went silent or the connection was lost.
  bool complete() const { return whole_; }
  // The next request goes over the same connection when the reply before it was read to its end.
  void keepOpen(bool keep) { keep_ = keep; }
  // Asked every 20 ms while the other side is silent. False: the reply is not waited for any more.
  void waitWhile(bool (*wanted)()) { wanted_ = wanted; }
  void close();                            // also gives back the memory of a secure connection

  // A WebSocket (zaparoo.cpp). Asks for one; 101 when it is open, else the HTTP status it was
  // refused with, or -1. After that the connection is read and written as it is, not as replies.
  int upgrade(const std::string& host, uint16_t port, const std::string& path, uint32_t timeoutMs);
  bool waiting() { return c_->available() > 0; }            // something came in
  bool linked() { return c_->connected(); }
  size_t take(uint8_t* buf, size_t n);     // all n bytes; fewer when the other side went silent
  bool write(const uint8_t* buf, size_t n) { return c_->write(buf, n) == n; }
  ~Http() { close(); }

 private:
  int byte();                              // -1 on timeout or close
  bool line(std::string& out);
  bool open(const std::string& host, uint16_t port, bool secure, uint32_t timeoutMs);
  int send(const std::string& host, uint16_t port, bool secure, const char* method, const std::string& path,
           const char* headers, const std::string& body, uint32_t timeoutMs);
  int replyHead();                         // reads the reply headers, returns the status
  void headers();
  size_t rawRead(uint8_t* buf, size_t n);
  WiFiClient plain_;
  WiFiClientSecure* tls_ = nullptr;        // made for an https host, freed when it is closed
  Client* c_ = &plain_;                    // the one of the two that is in use
  uint32_t timeout_ = 4000;
  bool (*wanted_)() = nullptr;
  long remaining_ = -1;                    // content-length left, -1 unknown
  bool chunked_ = false, done_ = false, whole_ = false;
  long chunkLeft_ = 0;
  bool keep_ = false, secure_ = false;
  std::string host_, location_, sid_;      // who is connected; where a redirect points; see sid()
  uint16_t port_ = 0;
};
