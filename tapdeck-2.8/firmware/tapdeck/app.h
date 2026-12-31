// State shared by the three tasks (screen, network, card reader) and the web API.
#pragma once
#include <WString.h>
#include <stdint.h>
#include <string>
#include <vector>

#include "songs.h"
#include "sonos.h"

namespace app {

enum Use { USE_MUSIC, USE_GAMES, USE_BOTH };      // what the device is for, as kept in the settings
enum Brightness { BRIGHT_HIGH, BRIGHT_MEDIUM, BRIGHT_LOW, BRIGHT_NIGHT };      // of the screen, as kept in the settings

// PLAY_LINK starts from the beginning. PLAY_CARD goes on when the room has that music already.
// PLAY_IF_QUIET only starts when nothing plays.
enum CmdType { CMD_PLAY_LINK, CMD_PLAY_CARD, CMD_PLAY_IF_QUIET, CMD_TRANSPORT, CMD_REFRESH_ROOMS };
struct Cmd {
  CmdType type;
  std::string arg;
};

struct State {
  bool apMode = false, wifiUp = false, nfcOk = false, sonosSeen = false;
  uint32_t wifiLostAt = 0;         // when it was last lost; 0 before the first time it was joined
  std::string ip, ssid;
  Brightness brightness = BRIGHT_HIGH;
  std::vector<sonos::Room> rooms;
  std::string roomUuid, roomName;
  // now playing
  bool trackValid = false;
  std::string playedFrom;          // the address of the album or playlist it came from; empty when not known
  sonos::Track track;
  uint32_t trackAt = 0;            // when the speaker gave track.position
  // the last try at the album cover, for the status the app and a browser can read
  std::string coverFrom;           // "speaker", or the name of the picture server
  int coverHttp = 0, coverDecode = 0, coverMs = 0;   // HTTP status, the decoder's code (0 = drawn), time taken
  int transport = 0;               // 0 stopped, 1 playing, 2 paused, 3 changing
  // Next and Previous go through the songs on the screen, ahead of the speaker
  songs::List songs;               // of the speaker's queue. Only the network task changes it
  bool songsRight = false;         // they agree with what the speaker says it plays
  int songCount = 0;               // in the whole queue; 0 when not known
  sonos::Order order = sonos::ORDER_UNKNOWN;
  songs::Skip skip;
  sonos::Track skipped;            // the song gone to; without a title while the list does not reach there
  bool shuffle = false;            // as chosen here, or as the room plays its queue. The next card starts that way too
  bool shuffleTurned = false;      // chosen but not sent to the speaker yet
  uint32_t loadingUntil = 0;
  // the volume knob
  bool knobOk = false;
  int volume = -1;                 // of the room's group, 0 to 100; -1 when not known
  int volumeTurn = 0;              // turned but not sent to the speaker yet
  uint32_t volumeUntil = 0;        // the screen shows the volume until then
  // the volume in the app
  int roomVolume = -1;             // as last heard from the speaker; -1 when not known
  int volumeSet = -1;              // chosen but not sent to the speaker yet; -1: nothing
  uint32_t statusAt = 0;           // when somebody last asked for the status: only then the volume is looked up
  // games on a MiSTer (games.cpp)
  Use use = USE_MUSIC;             // this and the address only change with a restart
  std::string mister;              // "mister.local" or "192.168.1.60", with or without a port
  bool misterSeen = false;
  bool gameOn = false;             // one runs
  std::string gameTitle, gameSystem;
  bool gameFront = false;          // while music plays as well: the game has the screen
  std::string gameWanted;          // to be started: the text of its card
  bool gameStop = false;           // to be stopped
  uint32_t stopSureUntil = 0;      // Stop was tapped once: the second tap counts until then
  // card on the pad
  bool cardPresent = false;
  std::string cardUid, cardLink;
  bool toMusic = false;            // a music card was put down: whatever lies over the music is closed
  std::string tappedLink;          // the card before, when it was only tapped: tapped again, its album starts over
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
void skip(int by);                   // Next (1) and Previous (-1)
void selectRoom(const std::string& uuid);
bool armWrite(const std::string& link, std::string& what);   // false: neither a link the speakers can play nor a game
void startGame(const std::string& script);
void stopGame();
void cancelWrite();
void setBrightness(Brightness level);      // at once, and kept
bool setShuffle(bool on);                  // False: there is no room to set it in
bool setVolume(int level);                 // of the room's group, 0 to 100. False: there is no room to set it in
void saveWifi(const std::string& ssid, const std::string& pass);   // stores and restarts
void saveUse(Use use, const std::string& mister);                  // the same
// The song on the screen: the one that plays, or the one gone to from there. The caller holds the lock.
const sonos::Track& shownTrack();
// The cover area as it is on the screen now, for board::pushArt(); -1 when another screen is up.
int artOn(int screen);
String json(const std::string& s);                                  // as a JSON string, quotes included
void drawNow();                                                    // redraws the screen; loop task only

void webBegin();
void webLoop();

}  // namespace app
