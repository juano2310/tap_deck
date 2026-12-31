// The screen: what is drawn and what a touch means. No hardware in here, so the host
// harness can render every screen to an image.
#pragma once
#include <stdint.h>
#include <string>
#include <vector>

namespace ui {

enum Screen : uint8_t { BOOT, SETUP, IDLE, PLAYING, ROOMS, WRITE, MESSAGE, PAIR, UPDATE, GAME, MENU };
enum Transport : uint8_t { STOPPED, RUNNING, PAUSED, LOADING };
enum Status : uint8_t { ST_OFF, ST_OK, ST_ALERT, ST_MUTED };
enum Action : uint8_t { A_NONE, A_PREV, A_TOGGLE, A_NEXT, A_OPEN_ROOMS, A_PICK_ROOM, A_BACK, A_CANCEL,
                        A_SHOW_GAME, A_SHOW_MUSIC, A_STOP_GAME, A_OPEN_MENU, A_PICK_ITEM };
// What a row of the menu is about. The three uses are in the order of app::Use, the four levels in that of app::Brightness.
enum Item : uint8_t { I_ROOM, I_GAME, I_MUSIC, I_USE, I_WIFI, I_FOR_MUSIC, I_FOR_GAMES, I_FOR_BOTH, I_NEW_WIFI,
                      I_BRIGHTNESS, I_BRIGHT_HIGH, I_BRIGHT_MEDIUM, I_BRIGHT_LOW, I_BRIGHT_NIGHT, I_SHUFFLE };

struct Event {
  Action action = A_NONE;
  int index = 0;           // the room, or the Item
};

struct Row {
  Item item;
  std::string text, value;     // "Room", "Living Room"
  bool on;                     // the one that is chosen now
};

struct Model {
  Screen screen = BOOT;
  // top bar status on the Boot, Setup and Idle screens
  Status status = ST_MUTED;
  std::string statusText = "Starting";
  // device
  bool gamesOnly = false;  // it is for games only: there are no rooms, and no music
  std::string room;        // selected room; the MiSTer's address when it is for games only
  std::string address;     // "tapdeck.local  192.168.1.57"
  std::string apName, apPage;
  bool setupLeaves = false;    // the setup network was asked for in the menu: there is a way back
  // now playing: a song, or on the Game screen the game, its system and where it runs
  std::string title, artist, album;
  int icon = 0;            // stands where a cover may come or not; its place in fontIcon, from 1 on
  std::string source;      // under the icon: "Line-in", when the title is the name it was given
  bool skips = true;       // there is a song before and after this one
  bool otherRuns = false;  // a game runs behind the music, or music plays behind the game
  bool stopSure = false;   // Stop was tapped once and asks if you are sure
  Transport transport = STOPPED;
  int position = 0, duration = 0;   // seconds
  bool volumeShown = false;         // the knob is being turned: the volume stands where the title was
  int volume = -1;                  // 0 to 100, -1 while the speaker has not said it yet
  // room list
  std::vector<std::string> rooms;
  int roomSelected = -1;
  // the menu, or a page of it
  std::string menuTitle;
  std::vector<Row> menu;
  std::vector<std::string> menuFoot;     // what it says under the rows
  // write a card
  std::string writeWhat;   // "Spotify album"
  // Bluetooth pairing and firmware update
  std::string pairCode;    // "123 456"
  int updatePercent = -1;
  // result message
  bool messageOk = true;
  std::string messageTag, messageHead, messageLine1, messageLine2;
};

// Cover square on the Playing and Game screens: the upper part of the screen, from edge to edge. The
// network task and the game task draw into it.
constexpr int ART_X = 0, ART_Y = 0, ART_SIZE = 320;
// Changes every time the cover area was wiped; a cover drawn for an older value is stale. -1 while it
// is being wiped.
int artEpoch();

void render(const Model& m, uint32_t nowMs);
Event touch(const Model& m, bool down, int x, int y);
// The knob: pressed, it opens the menu, as a tap on a song's cover does. In a list it goes from row to row, and pressed it takes one.
// Turned on another screen it does nothing here: there it is the volume.
Event knob(const Model& m, int steps, bool press);
bool isList(const Model& m);
void invalidate();  // forces a full redraw on the next render

}  // namespace ui
