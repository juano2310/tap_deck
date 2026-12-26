#include "text.h"

#include <stdlib.h>
#include <string.h>

namespace text {

std::string xmlEscape(const std::string& s) {
  std::string o;
  o.reserve(s.size() + 16);
  for (char c : s) {
    switch (c) {
      case '&': o += "&amp;"; break;
      case '<': o += "&lt;"; break;
      case '>': o += "&gt;"; break;
      case '"': o += "&quot;"; break;
      case '\'': o += "&apos;"; break;
      default: o += c;
    }
  }
  return o;
}

static void appendUtf8(std::string& o, uint32_t cp) {
  if (cp < 0x80) o += (char)cp;
  else if (cp < 0x800) { o += (char)(0xC0 | (cp >> 6)); o += (char)(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) { o += (char)(0xE0 | (cp >> 12)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
  else { o += (char)(0xF0 | (cp >> 18)); o += (char)(0x80 | ((cp >> 12) & 0x3F)); o += (char)(0x80 | ((cp >> 6) & 0x3F)); o += (char)(0x80 | (cp & 0x3F)); }
}

std::string xmlUnescape(const std::string& s) {
  std::string o;
  o.reserve(s.size());
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] != '&') { o += s[i]; continue; }
    size_t e = s.find(';', i);
    if (e == std::string::npos || e - i > 9) { o += '&'; continue; }
    std::string n = s.substr(i + 1, e - i - 1);
    if (n == "amp") o += '&';
    else if (n == "lt") o += '<';
    else if (n == "gt") o += '>';
    else if (n == "quot") o += '"';
    else if (n == "apos") o += '\'';
    else if (n.size() > 1 && n[0] == '#') {
      uint32_t cp = (n[1] == 'x' || n[1] == 'X') ? strtoul(n.c_str() + 2, nullptr, 16) : strtoul(n.c_str() + 1, nullptr, 10);
      appendUtf8(o, cp ? cp : '?');
    } else { o += '&'; continue; }
    i = e;
  }
  return o;
}

bool xmlTag(const std::string& xml, const char* tag, std::string& out, size_t from) {
  std::string open = std::string("<") + tag;
  size_t p = from;
  while ((p = xml.find(open, p)) != std::string::npos) {
    char c = p + open.size() < xml.size() ? xml[p + open.size()] : 0;
    if (c == '>' || c == ' ' || c == '/') break;
    p += open.size();
  }
  if (p == std::string::npos) return false;
  size_t gt = xml.find('>', p);
  if (gt == std::string::npos) return false;
  if (xml[gt - 1] == '/') { out.clear(); return true; }
  std::string close = std::string("</") + tag + ">";
  size_t e = xml.find(close, gt + 1);
  if (e == std::string::npos) return false;
  out = xml.substr(gt + 1, e - gt - 1);
  return true;
}

bool xmlAttr(const std::string& t, const char* name, std::string& out) {
  std::string key = std::string(" ") + name + "=\"";
  size_t p = t.find(key);
  if (p == std::string::npos) return false;
  p += key.size();
  size_t e = t.find('"', p);
  if (e == std::string::npos) return false;
  out = t.substr(p, e - p);
  return true;
}

int hmsToSeconds(const std::string& s) {
  int parts[3] = {0, 0, 0}, n = 0;
  const char* p = s.c_str();
  if (!*p || *p < '0' || *p > '9') return -1;
  while (*p && n < 3) {
    parts[n++] = atoi(p);
    while (*p && *p != ':') p++;
    if (*p == ':') p++;
  }
  if (n != 3) return -1;
  return parts[0] * 3600 + parts[1] * 60 + parts[2];
}

bool splitUrl(const std::string& url, Url& out) {
  size_t at;
  if (url.compare(0, 7, "http://") == 0) { out.secure = false; at = 7; }
  else if (url.compare(0, 8, "https://") == 0) { out.secure = true; at = 8; }
  else return false;
  size_t end = url.find_first_of("/?#", at);
  std::string host = url.substr(at, end == std::string::npos ? std::string::npos : end - at);
  out.port = out.secure ? 443 : 80;
  size_t colon = host.rfind(':');
  if (colon != std::string::npos) {
    int port = atoi(host.c_str() + colon + 1);
    if (port <= 0 || port > 65535) return false;
    out.port = (uint16_t)port;
    host.erase(colon);
  }
  if (host.empty()) return false;
  out.host = host;
  out.path = end == std::string::npos ? std::string("/") : url.substr(end);
  if (out.path[0] != '/') out.path = "/" + out.path;        // "http://host?x"
  size_t hash = out.path.find('#');
  if (hash != std::string::npos) out.path.erase(hash);
  return true;
}

std::string urlHost(const std::string& url) {
  size_t p = url.find("://");
  p = (p == std::string::npos) ? 0 : p + 3;
  size_t e = url.find_first_of(":/", p);
  return url.substr(p, e == std::string::npos ? std::string::npos : e - p);
}

}  // namespace text
