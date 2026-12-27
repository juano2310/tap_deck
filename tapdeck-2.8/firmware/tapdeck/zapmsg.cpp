#include "zapmsg.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

namespace zapmsg {

static const size_t LONGEST = 400;      // of a text that is kept, as long as a card's; the rest of it is dropped

std::string quote(const std::string& s) {
  static const char* digits = "0123456789abcdef";
  std::string o = "\"";
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
    else if (c < 0x20) { o += "\\u00"; o += digits[c >> 4]; o += digits[c & 15]; }
    else o += (char)c;
  }
  return o + "\"";
}

std::string request(const char* id, const char* method, const std::string& params) {
  std::string o = std::string("{\"jsonrpc\":\"2.0\",\"id\":\"") + id + "\",\"method\":\"" + method + "\"";
  if (!params.empty()) o += ",\"params\":" + params;
  return o + "}";
}

std::string frame(Opcode opcode, const std::string& payload, uint32_t mask) {
  std::string o;
  o.reserve(payload.size() + 8);
  o += (char)(0x80 | opcode);
  if (payload.size() < 126) o += (char)(0x80 | payload.size());
  else { o += (char)(0x80 | 126); o += (char)(payload.size() >> 8); o += (char)payload.size(); }
  const char key[4] = {(char)(mask >> 24), (char)(mask >> 16), (char)(mask >> 8), (char)mask};
  o.append(key, 4);
  for (size_t i = 0; i < payload.size(); i++) o += (char)(payload[i] ^ key[i & 3]);
  return o;
}

// ---- reading a message

void Reader::begin() {
  m_ = Message();
  for (std::string& n : name_) n.clear();
  into_ = nullptr;
  objects_ = 0;
  depth_ = 0;
  done_ = quoted_ = isName_ = wantName_ = escaped_ = picture_ = false;
  hex_ = 0;
  code_ = high_ = 0;
}

void Reader::choose() {
  into_ = nullptr;
  picture_ = false;
  if (depth_ < 1 || depth_ > 3) return;
  for (int d = 1; d <= depth_; d++)
    if (!(objects_ >> d & 1)) return;           // inside a list: nothing in there is looked for
  const std::string& a = name_[1];
  const std::string& b = name_[2];
  if (depth_ == 1) {
    if (a == "id") into_ = &m_.id;
    else if (a == "method") into_ = &m_.method;
  } else if (depth_ == 2 && a == "error") {
    if (b == "message") into_ = &m_.error;
  } else if (depth_ == 2 && (a == "result" || a == "params")) {
    if (b == "mediaName") into_ = &m_.title;
    else if (b == "systemName") into_ = &m_.system;
    else if (b == "mediaId") into_ = &m_.mediaId;
    else if (b == "zapScript") into_ = &m_.script;
    else if (b == "slot") into_ = &m_.slot;
    else if (b == "reason") into_ = &m_.reason;
    else if (b == "contentType") into_ = &m_.pictureType;
    else if (b == "data" && a == "result") picture_ = true;
  } else if (depth_ == 3 && a == "error" && b == "data" && name_[3] == "category") {
    into_ = &m_.category;
  }
}

void Reader::add(char c) {
  if (into_ && into_->size() < LONGEST) *into_ += c;
}

void Reader::addCode(uint32_t code) {
  if (code < 0x80) add((char)code);
  else if (code < 0x800) { add((char)(0xC0 | code >> 6)); add((char)(0x80 | (code & 63))); }
  else if (code < 0x10000) { add((char)(0xE0 | code >> 12)); add((char)(0x80 | (code >> 6 & 63))); add((char)(0x80 | (code & 63))); }
  else { add((char)(0xF0 | code >> 18)); add((char)(0x80 | (code >> 12 & 63))); add((char)(0x80 | (code >> 6 & 63))); add((char)(0x80 | (code & 63))); }
}

bool Reader::feed(char c) {
  if (done_) return false;
  if (quoted_) {
    if (hex_) {
      int v = c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : 0;
      code_ = code_ << 4 | (uint32_t)v;
      if (--hex_ == 0) {
        if (code_ >= 0xD800 && code_ < 0xDC00) high_ = code_;          // the first half of a pair
        else if (code_ >= 0xDC00 && code_ < 0xE000) { if (high_) addCode(0x10000 + ((high_ - 0xD800) << 10) + (code_ - 0xDC00)); high_ = 0; }
        else addCode(code_);
      }
    } else if (escaped_) {
      escaped_ = false;
      if (c == 'u') { hex_ = 4; code_ = 0; }
      else add(c == 'n' || c == 't' || c == 'r' ? ' ' : c == 'b' || c == 'f' ? ' ' : c);
    } else if (c == '\\') {
      escaped_ = true;
    } else if (c == '"') {
      quoted_ = false;
      if (isName_) choose();
      else { into_ = nullptr; picture_ = false; }
    } else {
      if (!isName_ && picture_) return true;
      add(c);
    }
    return false;
  }
  switch (c) {
    case '{':
    case '[':
      if (depth_ == 1 && c == '{' && name_[1] == "error") m_.failed = true;
      into_ = nullptr;
      picture_ = false;
      if (++depth_ > 30) { done_ = true; return false; }                // nothing Zaparoo sends is that deep
      if (c == '{') objects_ |= 1u << depth_; else objects_ &= ~(1u << depth_);
      wantName_ = c == '{';
      break;
    case '}':
    case ']':
      into_ = nullptr;
      wantName_ = false;
      if (--depth_ <= 0) done_ = true;
      break;
    case ',':
      into_ = nullptr;
      wantName_ = depth_ > 0 && (objects_ >> depth_ & 1);
      break;
    case '"':
      quoted_ = true;
      isName_ = wantName_;
      if (isName_) {
        wantName_ = false;
        into_ = depth_ <= 3 ? &name_[depth_] : nullptr;
        if (into_) into_->clear();
      }
      break;
    case ':': case ' ': case '\t': case '\r': case '\n':
      break;
    default:                                    // a number, true, false or null
      if (into_ && (isdigit((unsigned char)c) || c == '-')) add(c);
  }
  return false;
}

int Base64::feed(char c) {
  int v;
  if (c >= 'A' && c <= 'Z') v = c - 'A';
  else if (c >= 'a' && c <= 'z') v = c - 'a' + 26;
  else if (c >= '0' && c <= '9') v = c - '0' + 52;
  else if (c == '+') v = 62;
  else if (c == '/') v = 63;
  else return -1;                               // the = at the end
  bits_ = bits_ << 6 | (uint32_t)v;
  have_ += 6;
  if (have_ < 8) return -1;
  have_ -= 8;
  return bits_ >> have_ & 0xFF;
}

// ---- game cards

bool isGame(const std::string& s) {
  if (s.size() > 400 || s.find("||") != std::string::npos) return false;     // || goes on with another command
  for (unsigned char c : s)
    if (c < 0x20) return false;
  if (s.compare(0, 8, "**launch") == 0) return s.size() > 9;
  size_t slash = s.find('/');
  return s[0] == '@' && slash != std::string::npos && slash > 1 && slash + 1 < s.size();
}

std::string nameOf(const std::string& s) {
  if (s.compare(0, 2, "**") == 0 && s.compare(0, 8, "**launch") != 0) return "MiSTer command";
  std::string n = s;
  if (n[0] == '*') {                            // **launch.system:snes
    size_t colon = n.find(':');
    n = colon == std::string::npos ? "MiSTer command" : n.substr(colon + 1);
  }
  bool title = n[0] == '@';
  size_t slash = title ? n.find('/') : n.rfind('/');       // a title can have a / in it, a path ends with the name
  if (slash != std::string::npos) n = n.substr(slash + 1);
  size_t end = n.find('?');                     // ?launcher=...
  if (end != std::string::npos && end > 0 && n.find('=', end) != std::string::npos) n.resize(end);
  end = n.find(" (");
  if (end != std::string::npos && end > 0) n.resize(end);
  if (!title) {
    end = n.rfind('.');
    if (end != std::string::npos && end > 0 && n.size() - end <= 5) n.resize(end);
  }
  return n;
}

bool address(const std::string& text, std::string& host, uint16_t& port) {
  size_t colon = text.find(':');
  host = text.substr(0, colon);
  port = 7497;
  if (host.empty() || host.size() > 64) return false;
  for (unsigned char c : host)
    if (!isalnum(c) && c != '.' && c != '-') return false;
  if (colon == std::string::npos) return true;
  char* end;
  long p = strtol(text.c_str() + colon + 1, &end, 10);
  if (end == text.c_str() + colon + 1 || *end || p < 1 || p > 65535) return false;
  port = (uint16_t)p;
  return true;
}

}  // namespace zapmsg
