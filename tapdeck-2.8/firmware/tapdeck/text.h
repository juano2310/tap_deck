// Text helpers shared by the Sonos and NFC code. Plain C++, also built on the host for tests.
#pragma once
#include <stdint.h>
#include <string>

namespace text {

std::string xmlEscape(const std::string& s);
std::string xmlUnescape(const std::string& s);
// Text between <tag ...> and </tag>. `tag` includes its prefix, e.g. "dc:title".
bool xmlTag(const std::string& xml, const char* tag, std::string& out, size_t from = 0);
// Value of name="..." inside one tag's text.
bool xmlAttr(const std::string& tagText, const char* name, std::string& out);
int hmsToSeconds(const std::string& hms);   // "0:03:27" -> 207, -1 if not a time
// An address taken apart: "https://host:8443/a/b?c" -> secure, "host", 8443, "/a/b?c".
struct Url {
  bool secure = false;
  std::string host;
  uint16_t port = 80;
  std::string path;
};
bool splitUrl(const std::string& url, Url& out);   // false when it is not an http:// or https:// address
std::string urlHost(const std::string& url); // "http://192.168.1.20:1400/xml/x.xml" -> "192.168.1.20"

}  // namespace text
