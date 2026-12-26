// State shared by the three tasks (screen, network, card reader) and the web API.
#pragma once
#include <WString.h>
#include <stdint.h>
#include <string>
#include <vector>

#include "sonos.h"

namespace app {

enum CmdType { CMD_PLAY_LINK, CMD_TRANSPORT, CMD_REFRESH_ROOMS };
struct Cmd {
  CmdType type;
  std::string arg;
};

struct State {
  bool apMode = false, wifiUp = false, nfcOk = false, sonosSeen = false;
  uint32_t wifiLostAt = 0;         // when it was last lost; 0 before the first time it was joined
  std::string ip, ssid;
  std::vector<sonos::Room> rooms;
  std::string roomUuid, roomName;
  // now playing
  bool trackValid = false;
  sonos::Track track;
  uint32_t trackAt = 0;            // when the speaker gave track.position
  // the last try at the album cover, for the status the app and a browser can read
  std::string coverFrom;           // "speaker", or the name of the picture server
  int coverHttp = 0, coverDecode = 0, coverMs = 0;   // HTTP status, the decoder's code (0 = drawn), time taken
  int transport = 0;               // 0 stopped, 1 playing, 2 paused, 3 changing
  uint32_t loadingUntil = 0;
  // the volume knob
  bool knobOk = false;
  int volume = -1;                 // of the room's group, 0 to 100; -1 when not known
  int volumeTurn = 0;              // turned but not sent to the speaker yet
  uint32_t volumeUntil = 0;        // the screen shows the volume until then
  // card on the pad
  bool cardPresent = false;
  std::string cardUid, cardLink;
  // writing a card
  bool writeArmed = false;
  std::string writeLink, writeWhat;
  std::string writeState = "idle"; // idle, armed, done, failed
  std::string writeMessage;
  // result message on the screen
  uint32_t messageUntil = 0;
  bool messageOk = true;
  std::string messageTag, messageHead, messageLine1, messageLine2;
  std::vector<Cmd> commands;
};

extern State state;
void lock();
void unlock();
struct Guard {
  Guard() { lock(); }
  ~Guard() { unlock(); }
};

// These take the lock themselves.
void push(CmdType type, const std::string& arg = "");
void message(bool ok, const char* tag, const std::string& head, const std::string& line1 = "",
             const std::string& line2 = "", uint32_t ms = 3500);
void selectRoom(const std::string& uuid);
bool armWrite(const std::string& link, std::string& what);   // false: not a link the speakers can play
void cancelWrite();
void saveWifi(const std::string& ssid, const std::string& pass);   // stores and restarts
String json(const std::string& s);                                  // as a JSON string, quotes included
void drawNow();                                                    // redraws the screen; loop task only

void webBegin();
void webLoop();

}  // namespace app
