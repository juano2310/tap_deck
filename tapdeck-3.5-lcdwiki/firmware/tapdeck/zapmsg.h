// What goes to and comes from Zaparoo, the program that starts games on a MiSTer: WebSocket frames,
// JSON messages, pictures inside them, and the text on a game card. Messages are read a character at
// a time and only the few texts below are kept, so a long one costs no memory.
// Plain C++, also built on the host for tests.
#pragma once
#include <stdint.h>
#include <string>

namespace zapmsg {

std::string quote(const std::string& s);      // as a JSON string, quotes included

// One request, e.g. request("run", "run", "{\"text\":\"@SNES/F-Zero\"}"). The answer carries the id.
std::string request(const char* id, const char* method, const std::string& params = "");

enum Opcode : uint8_t { CONTINUED = 0, TEXT = 1, CLOSE = 8, PING = 9, PONG = 10 };
// A whole frame as a client sends it. `mask` is any number: the protocol wants a new one each time.
std::string frame(Opcode opcode, const std::string& payload, uint32_t mask);

struct Message {
  std::string id;                             // of the request this answers; empty for a notification
  std::string method;                         // of a notification: "media.started"
  bool failed = false;                        // the answer is an error: see error and category
  std::string error, category;
  std::string title, system, mediaId, script; // the game it is about; script is the text its card has
  std::string slot, reason;
  std::string pictureType;                    // "image/jpeg"
};

class Reader {
 public:
  void begin();
  // Takes the next character. True when it is one of the picture's (base64): those are not kept.
  bool feed(char c);
  bool done() const { return done_; }         // the message was read to its end
  const Message& message() const { return m_; }

 private:
  void add(char c);
  void addCode(uint32_t code);
  void choose();                              // where the value that comes next goes
  Message m_;
  std::string name_[4];                       // the names that lead to the value, down to the third level
  std::string* into_ = nullptr;
  uint32_t objects_ = 0;                      // a bit for each level: an object, not a list
  int depth_ = 0;
  bool done_ = false, quoted_ = false, isName_ = false, wantName_ = false, escaped_ = false, picture_ = false;
  int hex_ = 0;                               // digits of a \u escape still to come
  uint32_t code_ = 0, high_ = 0;
};

class Base64 {
 public:
  int feed(char c);                           // the next byte, -1 when it takes more characters

 private:
  uint32_t bits_ = 0;
  int have_ = 0;
};

// Is this what the web API may start and write on a card? "@System/Title", or a launch command.
// Zaparoo knows other commands too. A card that has one of those is passed on, as its own reader would.
bool isGame(const std::string& script);
// What to call it on the screen: "@Arcade/Moon Patrol (region:us)" -> "Moon Patrol"
std::string nameOf(const std::string& script);

// "mister.local", "10.0.0.5:7497" taken apart. False when it is not an address.
bool address(const std::string& text, std::string& host, uint16_t& port);

}  // namespace zapmsg
