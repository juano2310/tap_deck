// Tap Deck - tap an NFC card, the album plays on Sonos or the game starts on a MiSTer; the screen
// shows what is playing.
// The board is described in config.h and driven in board.cpp.
//
// These tasks share app::state:
//   loop()    screen, touch, web API
//   netTask   Sonos: rooms, commands, now playing, album cover (not when the device is for games only)
//   games     MiSTer: starts and stops games, what runs, its cover (games.cpp; only when games are on)
//   nfcTask   card reader
//   ble       Bluetooth link to the app (ble.cpp)
#include <Arduino.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_heap_caps.h>

#include <atomic>
#include <deque>

#include "app.h"
#include "art.h"
#include "arturl.h"
#include "ble.h"
#include "board.h"
#include "config.h"
#include "covers.h"
#include "games.h"
#include "gfx.h"
#include "http.h"
#include "knob.h"
#include "nfc.h"
#include "radio.h"
#include "sharelink.h"
#include "text.h"
#include "ui.h"
#include "updater.h"
#include "zapmsg.h"

// Stack sizes here and in setup() leave more than twice what the tasks were seen to use (the
// [health] line helped measure it). On the board without extra memory, Bluetooth leaves the heap
// little room, and every kilobyte kept back for a stack is one the room list cannot have.
// build_opt.h (2.8" board only) trims Bluetooth for the same reason: one phone at a time, no scanning.
// The network task has more than the others: a secure connection for a cover is set up on its stack.
SET_LOOP_TASK_STACK_SIZE(12 * 1024);

#define LOG(...) Serial.printf(__VA_ARGS__)

namespace app {

State state;
static SemaphoreHandle_t stateLock;
static Preferences prefs;
static std::atomic<int> uiScreen{ui::BOOT};
static const int backlights[] = BACKLIGHT_PERCENTS;      // in the order of Brightness

void lock() { xSemaphoreTake(stateLock, portMAX_DELAY); }
void unlock() { xSemaphoreGive(stateLock); }

void push(CmdType type, const std::string& arg) {
  Guard g;
  if (state.use == USE_GAMES) return;        // nobody would take them
  if (type == CMD_PLAY_LINK || type == CMD_PLAY_CARD) state.skip.stop();
  if (state.commands.size() < 8) state.commands.push_back({type, arg});
}

void message(bool ok, const char* tag, const std::string& head, const std::string& l1, const std::string& l2, uint32_t ms) {
  Guard g;
  state.messageOk = ok;
  state.messageTag = tag;
  state.messageHead = head;
  state.messageLine1 = l1;
  state.messageLine2 = l2;
  state.messageUntil = millis() + ms;
  if (!state.messageUntil) state.messageUntil = 1;
}

const sonos::Track& shownTrack() { return state.skip.place() ? state.skipped : state.track; }

// Looks up the song gone to. The caller holds the lock.
static void findSkipped() {
  int place = state.skip.place();
  if (!place || (state.songsRight && state.songs.get(place, state.skipped))) return;
  if (state.track.number == place) { state.skipped = state.track; return; }             // the speaker is there
  if (state.skipped.number == place && !state.skipped.title.empty()) return;            // it was known a moment ago
  state.skipped = sonos::Track();
  state.skipped.number = place;
}

// The screen goes there at once, as often as this is called. The network task sends the speaker after it
// when that stops (sendSkip). Where the songs around are not known the speaker is asked for each step.
void skip(int by) {
  {
    Guard g;
    const sonos::Track& t = state.track;
    uint32_t now = millis();
    bool loading = state.loadingUntil && (int32_t)(state.loadingUntil - now) > 0;       // another album: the songs are still of the old one
    int from = state.skip.place(), to = 0;
    if (!from && state.trackValid && !loading && t.source == sonos::QUEUE && !t.follows) from = t.number;
    if (from && state.order != sonos::NOT_QUEUED) to = songs::beside(from, by, state.songCount, state.order == sonos::ROUND);
    sonos::Track there;
    bool known = to && to != from &&
                 ((sonos::inOrder(state.order) && state.songCount) || (state.songsRight && state.songs.get(to, there)));
    if (known) {
      if (!state.skip.place()) state.skipped = sonos::Track();            // of the last time, maybe of another album
      state.skip.go(to, now);
      findSkipped();
      return;
    }
    if (state.skip.place()) return;          // the first song or the last one: it stays there
    // The speaker may know what comes before the first song or after the last. Asked once is enough.
    if ((sonos::inOrder(state.order) || state.songsRight) && state.songCount && !state.commands.empty()) return;
  }
  push(CMD_TRANSPORT, by > 0 ? "Next" : "Previous");
}

void selectRoom(const std::string& uuid) {
  std::string name;
  {
    Guard g;
    for (const sonos::Room& r : state.rooms)
      if (r.uuid == uuid) name = r.name;
    state.roomUuid = uuid;
    state.roomName = name;
    state.trackValid = false;
    state.tappedLink.clear();
    state.skip.stop();
    state.roomVolume = state.volumeSet = -1;
    state.shuffleTurned = false;             // the new room says how it plays
    state.songsRight = false;
    state.order = sonos::ORDER_UNKNOWN;
  }
  prefs.putString("room", uuid.c_str());
  prefs.putString("roomName", name.c_str());
}

static std::string describe(const sharelink::Item& it) {
  return std::string(sharelink::serviceName(it.service)) + " " + it.kind;
}

bool armWrite(const std::string& link, std::string& what) {
  sharelink::Item it;
  if (sharelink::parse(link, it)) what = describe(it);
  else if (zapmsg::isGame(link)) what = zapmsg::nameOf(link);
  else return false;
  Guard g;
  state.writeArmed = true;
  state.writeLink = link;
  state.writeWhat = what;
  state.writeState = "armed";
  state.writeMessage.clear();
  state.messageUntil = 0;
  return true;
}

void cancelWrite() {
  Guard g;
  state.writeArmed = false;
  if (state.writeState == "armed") state.writeState = "idle";
}

void startGame(const std::string& script) {
  message(true, "Game", "Starting.", zapmsg::nameOf(script), "", 10000);      // until it runs, at most
  Guard g;
  state.gameWanted = script;
  state.gameStop = false;
}

void stopGame() {
  Guard g;
  state.gameStop = true;
  state.gameWanted.clear();
}

int artOn(int screen) {
  int epoch = ui::artEpoch();                // in this order: loop() notes the screen before it draws it
  return uiScreen.load() == screen ? epoch : -1;
}

void saveUse(Use use, const std::string& mister) {
  prefs.putInt("use", use);
  prefs.putString("mister", mister.c_str());
  delay(200);
  ESP.restart();
}

void setBrightness(Brightness level) {
  {
    Guard g;
    if (state.brightness == level) return;
    state.brightness = level;
  }
  board::backlight(backlights[level]);
  prefs.putInt("brightness", level);
}

bool setShuffle(bool on) {
  Guard g;
  if (!state.wifiUp || state.roomUuid.empty() || state.use == USE_GAMES) return false;
  state.shuffle = on;
  state.shuffleTurned = true;
  return true;
}

bool setVolume(int level) {
  Guard g;
  if (!state.wifiUp || state.roomUuid.empty() || state.use == USE_GAMES) return false;
  state.volumeSet = state.volume = state.roomVolume = constrain(level, 0, 100);
  state.volumeTurn = 0;
  state.volumeUntil = (millis() + 2000) | 1;            // the screen shows it, as when the knob is turned
  return true;
}

void saveWifi(const std::string& ssid, const std::string& pass) {
  bool moved;
  { Guard g; moved = ssid != state.ssid; }
  if (moved) prefs.remove("speakers");        // another network: the speakers saved are not on it
  prefs.putString("ssid", ssid.c_str());
  prefs.putString("pass", pass.c_str());
  delay(200);
  ESP.restart();
}

}  // namespace app

using app::Guard;
using app::state;

// ---------------------------------------------------------------- network task

static bool currentRoom(sonos::Room& out) {
  Guard g;
  for (const sonos::Room& r : state.rooms)
    if (r.uuid == state.roomUuid) { out = r; return true; }
  return false;
}

static std::string speakerIp;      // any speaker, used to ask for the room list
static std::string savedSpeakers;  // the addresses kept in the settings, commas between them

// Adds a speaker to a list of those to ask: three at most, none twice.
static void addSpeaker(std::vector<std::string>& list, const std::string& ip) {
  if (ip.empty() || list.size() >= 3) return;
  for (const std::string& have : list)
    if (have == ip) return;
  list.push_back(ip);
}

// Keeps the speaker that answered and two more in the settings. After a restart they are asked
// first: the search for speakers needs a kind of message that not every network passes on.
static void saveSpeakers(const std::vector<sonos::Room>& rooms) {
  std::vector<std::string> keep;
  addSpeaker(keep, speakerIp);
  for (const sonos::Room& r : rooms) addSpeaker(keep, r.ip);
  std::string list;
  for (const std::string& ip : keep) list += (list.empty() ? "" : ",") + ip;
  if (list == savedSpeakers) return;          // flash wears with every write: only when it changed
  savedSpeakers = list;
  app::prefs.putString("speakers", list.c_str());
}

// False when no speaker answered. The rooms known so far stay, and the screen says "Searching"
// only after three misses in a row: one lost answer is common while Bluetooth has the radio.
static bool refreshRooms() {
  static int misses = 0;
  std::vector<std::string> ask;      // the speaker that answered last time, then two others
  addSpeaker(ask, speakerIp);
  {
    Guard g;
    for (const sonos::Room& r : state.rooms) addSpeaker(ask, r.ip);
  }
  for (size_t from = 0; from < savedSpeakers.size();) {     // after a restart no room is known: the saved ones
    size_t comma = savedSpeakers.find(',', from);
    if (comma == std::string::npos) comma = savedSpeakers.size();
    addSpeaker(ask, savedSpeakers.substr(from, comma - from));
    from = comma + 1;
  }
  std::vector<sonos::Room> rooms;
  bool ok = false;
  for (size_t i = 0; i < ask.size() && !ok; i++) {
    ok = sonos::rooms(ask[i], rooms);
    if (ok) speakerIp = ask[i];
  }
  if (!ok) {
    std::string found;
    ok = sonos::discover(found) && sonos::rooms(found, rooms);
    if (ok) speakerIp = found;
  }
  std::string pick;
  LOG("[sonos] %d rooms via %s\n", (int)rooms.size(), ok ? speakerIp.c_str() : "no speaker");
  if (ok) saveSpeakers(rooms);       // here, while the new list is still in `rooms`
  {
    Guard g;
    misses = ok ? 0 : misses + 1;
    if (ok || misses >= 3) state.sonosSeen = ok;
    if (!ok) return false;
    state.rooms.swap(rooms);           // no second copy of the list
    if (state.roomUuid.empty() && state.rooms.size() == 1) pick = state.rooms[0].uuid;
    for (const sonos::Room& r : state.rooms)
      if (r.uuid == state.roomUuid) state.roomName = r.name;
  }
  if (!pick.empty()) app::selectRoom(pick);
  return true;
}

// Which album the room plays from is only told by the speaker's events. Until this time one may still
// be on its way; 0 once it came. Only the network task uses it.
static uint32_t albumBy = 0;

static void forgetAlbum() {
  albumBy = (millis() + 2000) | 1;
  Guard g;
  state.playedFrom.clear();
}

// The song in the queue the room was sent to while it was paused, 0 for none, ANY when the speaker chose
// it. Only the network task uses it.
const int ANY = -1;
static int restsAt = 0;

static void playLink(const std::string& link) {
  sharelink::Item it;
  if (!sharelink::parse(link, it)) { app::message(false, "Card", "Link not recognised.", link.substr(0, 30)); return; }
  sonos::Room room;
  if (!currentRoom(room)) {
    { Guard g; state.loadingUntil = 0; }
    app::message(false, "Card", "Choose a room first.");
    return;
  }
  bool mixed;
  { Guard g; state.loadingUntil = millis() + 8000; mixed = state.shuffle; }
  char key[8];
  snprintf(key, sizeof(key), "sn%d", (int)it.service);
  int preferred = app::prefs.getInt(key, 0), before = preferred;
  sonos::PlayResult r = sonos::play(room, it, mixed, preferred);
  forgetAlbum();
  restsAt = 0;
  LOG("[sonos] play %s %s in %s%s -> %d (account %d)\n", sharelink::serviceName(it.service), it.id.c_str(), room.name.c_str(),
      mixed ? ", mixed" : "", (int)r, preferred);
  if (r == sonos::PLAY_OK) {
    if (preferred != before) app::prefs.putInt(key, preferred);
    return;
  }
  { Guard g; state.loadingUntil = 0; }
  if (r == sonos::PLAY_REFUSED)
    app::message(false, "Failed", "The speaker refused it.", std::string("Is ") + sharelink::serviceName(it.service) + " added in the Sonos app?", "", 6000);
  else
    app::message(false, "Failed", "Speaker not reachable.", room.name, "", 5000);
}

// Seconds into the track now: the speaker says it at every poll, the clock counts on from there.
// The caller holds the lock.
static int positionNow(uint32_t now) {
  int p = state.track.position;
  if (state.transport == 1 && state.trackAt) p += (int)((now - state.trackAt) / 1000);
  return state.track.duration > 0 && p > state.track.duration ? state.track.duration : p;
}

// The caller holds the lock.
static void setTransport(int t, uint32_t now) {
  state.track.position = positionNow(now);
  state.trackAt = now;
  state.transport = t;
}

// A line-in or a radio station that was stopped is shown as paused: Play brings it back. The same for a
// song gone to while the music was paused. Not so the TV: it stops when it is turned off, and Play does
// not turn it on.
static int shownAs(int transport, const sonos::Track& t) {
  if (transport == 1) restsAt = 0;
  bool rests = t.source == sonos::LINE_IN || t.source == sonos::RADIO ||
               (t.number && (restsAt == ANY || t.number == restsAt));
  return transport == 0 && rests ? 2 : transport;
}

// The name of the line-in or the station that plays, which the speaker only gives when asked for it.
// Only the network task uses it.
static struct {
  std::string uri;                  // the source the rest is about
  std::string name, room, icon;
  uint32_t again = 0;               // when to ask once more, 0 for never
} source;

static void nameTrack(sonos::Track& t) {
  if (t.source != sonos::QUEUE && t.sourceUri == source.uri) sonos::nameTrack(t, source.name, source.room, source.icon);
}

// What the network task heard from the speaker. Only that task uses it.
static struct {
  uint32_t checkAt = 0;             // when to ask where in the track it is; the times here are 0 for never
  uint32_t missedAt = 0;            // when something changed without an event
  uint32_t lastAnswer = 0;
  bool regrouped = false;           // the room plays what another speaker tells it to
  // The tracks around the one that plays, whose covers are kept ready. Those of the queue: state.songs.
  sonos::Track next;                        // the one the speaker says comes next
  int nextAfter = 0;                        // the place in the queue of the one it said that about
  std::deque<sonos::Track> played;          // those before, the last one first
  int queueFor = -1;                        // the track state.songs was last begun for
  bool changed = true;                      // something in here is new
} heard;

const int PLAYED = 3;               // how many of those before are remembered

static bool due(uint32_t at) { return at && (int32_t)(millis() - at) >= 0; }

// Asks for the name of a source that has just begun to play, once.
static void askSource(const std::string& speaker) {
  std::string uri, ip;
  sonos::Source kind;
  {
    Guard g;
    kind = state.track.source;
    if (!state.trackValid || kind == sonos::QUEUE) return;
    if (state.track.sourceUri == source.uri && !due(source.again)) return;
    uri = state.track.sourceUri;
    source.name.clear();
    source.icon.clear();
    source.room.clear();
    for (const sonos::Room& r : state.rooms)              // a line-in can be another room's: its address says whose
      if (uri.find(r.uuid) != std::string::npos) { source.room = r.name; ip = r.ip; }
  }
  if (kind == sonos::RADIO) ip = speaker;
  source.uri = uri;
  bool ok = !ip.empty() && sonos::sourceName(ip, kind, source.name, source.icon);
  source.again = ok ? 0 : (millis() + 30000) | 1;
  Guard g;
  nameTrack(state.track);
  LOG("[sonos] %s%s, icon %d\n", sonos::sourceLabel(kind), ok ? "" : ", its name is not known", (int)state.track.icon);
}

// Shows what the speaker says by itself: another track, a pause.
static void readEvents() {
  sonos::Event e;
  while (sonos::nextEvent(e)) {
    uint32_t now = millis();
    nameTrack(e.track);
    const sonos::Track& t = e.track;
    bool other;
    {
      Guard g;
      other = e.hasTrack && !t.title.empty() &&
              (t.title != state.track.title || t.number != state.track.number || t.artist != state.track.artist);
      // Shuffle was turned on or off: the songs stand in another order now.
      const bool reordered = e.hasQueue && (e.order == sonos::MIXED) != (state.order == sonos::MIXED);
      if (other) {
        // From its first second on, as events do not say where it is; or it plays on at another place in the queue.
        const int position = reordered && t.title == state.track.title && t.artist == state.track.artist ? positionNow(now) : 0;
        state.track = t;
        state.track.position = position;
        state.trackAt = now;
        state.trackValid = true;
      }
      if (e.hasTrack) { state.playedFrom = e.from; albumBy = 0; }
      if (e.hasQueue) {
        if (e.songs != state.songCount || reordered) {       // or songs were put in or taken out: what is known may be wrong
          state.songs.clear();
          state.songsRight = false;
          heard.queueFor = -1;
          heard.changed = true;
        }
        state.songCount = e.songs;
        // How the room plays is what the menu and the app show. Music that is not from the queue says nothing about it.
        if (e.order != state.order && !state.shuffleTurned && (e.order == sonos::MIXED || sonos::inOrder(e.order)))
          state.shuffle = e.order == sonos::MIXED;
        state.order = e.order;
      }
      if (e.transport >= 0) e.transport = shownAs(e.transport, state.track);
      // Between two tracks a speaker is "changing" for a moment: no reason to show that it loads.
      if (e.transport >= 0 && e.transport != state.transport && !(e.transport == 3 && state.transport == 1)) setTransport(e.transport, now);
      if (e.transport == 1) state.loadingUntil = 0;
    }
    LOG("[events] state %d%s\n", e.transport, other ? ", another track" : "");
    if (e.hasTrack && t.follows) heard.regrouped = true;
    if (e.hasNext && e.next.artPath != heard.next.artPath) { heard.next = e.next; heard.queueFor = -1; heard.changed = true; }
    if (e.hasNext) heard.nextAfter = t.number;
    heard.checkAt = (now + 600) | 1;
    heard.missedAt = 0;
    heard.lastAnswer = now;
    e = sonos::Event();
  }
}

// A card was put down. When the room has its music already, whatever was done in other rooms since,
// that plays on, or goes on where it was paused. In a room that was only just chosen, the speaker's
// first event is waited for.
static void playCard(const sonos::Room& room, const std::string& me, const std::string& link) {
  for (;;) {
    if (!sonos::keepEvents(room.coordinatorIp, me)) { forgetAlbum(); break; }
    readEvents();
    if (!albumBy || due(albumBy)) break;
    delay(20);
  }
  sharelink::Item it;
  bool goesOn, waits;
  {
    Guard g;
    goesOn = sharelink::parse(link, it) && sharelink::isAt(it, state.playedFrom) && state.transport != 0;
    waits = goesOn && state.transport == 2;
    if (waits) setTransport(1, millis());
    if (goesOn) state.loadingUntil = 0;
  }
  if (goesOn) LOG("[nfc] the room has its music already: it %s\n", waits ? "goes on" : "plays on");
  if (!goesOn || (waits && !sonos::command(room.coordinatorIp, "Play"))) playLink(link);
}

// ---- album covers

struct Fetch {
  std::string name;                         // the cover on its way
  bool ahead = false;                       // it is for another track than the one on the screen: only kept, not drawn
  int place = 0;                            // state.skip.place() when that was last looked at
  int epoch = 0;
  uint32_t until = 0;                       // when it is given up
  bool dropped = false;                     // it made room for something else
};
static Fetch coming;

static int drawnEpoch = -1;                 // the screen and the cover that were drawn last, -1 while one is only there in part
static int paintedEpoch = -1;               // the last screen that got any of a cover
static std::string drawnName;

// Tracks of one album have one cover. Where the album is not known the title is in the name, as some
// sources give every track the same address for its cover.
static std::string coverName(const sonos::Track& t) {
  if (t.artPath.empty()) return std::string();
  return t.album.empty() ? t.artPath + "\n" + t.title : t.album + "\n" + t.artist;
}

static bool paint(int epoch, int x, int y, int w, int h, const uint16_t* px) {
  paintedEpoch = epoch;
  drawnEpoch = -1;                          // the one that was there has lost these rows
  return board::pushArt(epoch, x, y, w, h, px);
}

static bool artPush(void* ctx, int x, int y, int w, int h, const uint16_t* px) {
  return paint(*(int*)ctx, x, y, w, h, px);
}

// The cover of the track on the screen. False: gone to it with Next or Previous, and nothing is known of it yet.
static bool shownCover(std::string& name) {
  Guard g;
  const sonos::Track& t = app::shownTrack();
  if (state.skip.place() && t.title.empty()) return false;
  name = coverName(t);
  return true;
}

// True when the cover of the track on the screen is there as well. When it is not, but is kept, it is
// put there.
static bool coverShown() {
  std::string name;
  if (!shownCover(name)) return true;       // the one that is there stays until it is known
  int epoch = app::artOn(ui::PLAYING);
  if (epoch < 0) return false;              // a game has the place now, or another screen
  if (epoch == drawnEpoch && name == drawnName) return true;
  uint32_t began = millis();
  if (name.empty() || !covers::draw(name, artPush, &epoch, ui::ART_X, ui::ART_Y)) return false;
  drawnEpoch = epoch;
  drawnName = name;
  int took = (int)(millis() - began);
  LOG("[art] kept: %d ms\n", took);
  Guard g;
  state.coverFrom = "memory"; state.coverHttp = 200; state.coverDecode = 0; state.coverMs = took;
  return true;
}

// Which covers to keep, in the order they are fetched: that of the track on the screen, the next, the one
// before, and so on, as many as there is room for. Those of the queue go by their place in it.
enum { SHOWN = 0, NEXT = -1, BEFORE = -2 };  // BEFORE - n: the n-th of heard.played
static std::vector<int> plan;
static std::vector<std::string> hopeless;   // covers of the plan that could not be had

static bool planned(int which, sonos::Track& t) {
  if (which > 0) return state.songs.get(which, t);        // no lock: only this task changes them
  if (which == SHOWN) { Guard g; t = app::shownTrack(); }
  else if (which == NEXT) t = heard.next;
  else if (BEFORE - which < (int)heard.played.size()) t = heard.played[BEFORE - which];
  else return false;
  return true;
}

static void makePlan() {
  static sonos::Track now;                  // the one that plays
  static int at = 0;                        // the place of the one on the screen
  sonos::Order order;
  {
    Guard g;
    const sonos::Track& t = state.track;
    if (t.title != now.title || t.number != now.number || t.artist != now.artist || t.artPath != now.artPath) {
      if (!now.title.empty() && t.title != now.title) {
        heard.played.push_front(now);
        if (heard.played.size() > (size_t)PLAYED) heard.played.pop_back();
      }
      now = t;
      // What was said to come next plays now, or was about another track. What follows is not known yet.
      if (heard.next.artPath == now.artPath || (heard.nextAfter && heard.nextAfter != now.number)) heard.next = sonos::Track();
      heard.changed = true;
    }
    int place = state.skip.place() ? state.skip.place() : now.number;
    if (place != at) { at = place; heard.changed = true; }
    order = state.order;
  }
  if (!heard.changed) return;
  heard.changed = false;
  // The queue is only believed as long as it agrees with the speaker about the track that plays and the
  // next. It does not when it was changed or when the music is not from it. In mixed order the speaker was
  // seen to list the songs as it plays them; that is believed when it also says what comes next.
  const int n = now.number;
  sonos::Track t;
  bool right = order != sonos::NOT_QUEUED && state.songs.is(n, now.title);
  if (right && order == sonos::MIXED && heard.next.artPath.empty()) right = false;
  if (right && order != sonos::ONE && !heard.next.artPath.empty() && state.songs.get(n + 1, t)) right = t.artPath == heard.next.artPath;
  {
    Guard g;
    if (right) state.songs.trim(at - songs::REACH, at + songs::REACH, n);
    else state.songs.clear();               // asked for once more: see fillQueue()
    state.songsRight = right;
    app::findSkipped();
  }
  plan.clear();
  std::vector<std::string> names;
  const size_t most = covers::room() > 1 ? covers::room() : 1;
  auto add = [&](int which) {
    if (names.size() >= most || !planned(which, t)) return;
    std::string name = coverName(t);
    if (name.empty()) return;
    for (const std::string& have : names)
      if (have == name) return;
    names.push_back(name);
    plan.push_back(which);
  };
  add(SHOWN);
  if (!right) {
    add(NEXT);
    for (int i = 0; i < PLAYED; i++) add(BEFORE - i);
  }
  for (int step = 1; right && step <= songs::REACH; step++) {
    add(at + step);
    add(at - step);
    if (step == 2) add(n);                  // from far away one may go back to it
  }
  covers::keep(names);
  for (size_t i = hopeless.size(); i-- > 0;)              // out of reach: tried again when it comes back
    if (!covers::kept(hopeless[i])) hopeless.erase(hopeless.begin() + i);
}

// Asks for what is missing of the queue around the song on the screen. `near`: only when one of the
// next two either way is. False when there is nothing to ask.
static bool fillQueue(const std::string& speaker, bool near) {
  static uint32_t again = 0;
  const int most = gfx::ROOMY ? 20 : 4;     // at a time: the reply is held in memory
  int n, at, count;
  {
    Guard g;
    n = state.track.number;
    at = state.skip.place() ? state.skip.place() : n;
    count = state.songCount;
    if (state.order == sonos::NOT_QUEUED) return false;
  }
  if (n <= 0 || (again && !due(again))) return false;
  if (state.songs.empty()) {
    if (heard.queueFor == n) return false;  // it did not agree: not for this track again
    heard.queueFor = n;
  }
  auto missing = [&](int place) { return place >= 1 && (!count || place <= count) && !state.songs.asked(place); };
  const int reach = near ? 2 : songs::REACH;
  int from = 0, to = 0;
  // The one that plays comes first: without it the others are not believed.
  if (!state.songs.asked(n)) from = to = n;
  for (int d = 0; !from && d <= reach; d++) {
    if (missing(at + d)) from = to = at + d;
    else if (missing(at - d)) {
      from = to = at - d;
      while (to - from + 1 < most && from > at - songs::REACH && missing(from - 1)) from--;
    }
  }
  if (!from) return false;
  while (to - from + 1 < most && to < (at > n ? at : n) + songs::REACH && missing(to + 1)) to++;
  std::vector<sonos::Track> list;
  int total;
  bool ok = sonos::queue(speaker, from, to - from + 1, list, total);
  again = ok ? 0 : (millis() + 3000) | 1;
  if (!ok) { if (state.songs.empty()) heard.queueFor = -1; return true; }
  LOG("[sonos] songs %d to %d of %d\n", from, from + (int)list.size() - 1, total);
  Guard g;
  for (int i = 0; i <= to - from; i++) {
    bool there = i < (int)list.size();
    if (!there && !list.empty() && total >= from + i) break;             // it gave fewer than asked for: the rest next time
    if (!state.songs.put(from + i, there ? list[i] : sonos::Track())) { again = (millis() + 3000) | 1; break; }
  }
  if (total > 0 && !state.songCount) state.songCount = total;
  heard.changed = true;
  return true;
}

// Asked again and again while a cover comes in. A tap on Next or a card does not wait for it. When
// another track comes on the screen meanwhile, its cover does at once if it is kept; the one that is
// coming in is then loaded to its end if it is still one of those to keep.
static bool coverWanted() {
  if ((int32_t)(millis() - coming.until) >= 0) return false;
  size_t memory = heap_caps_get_free_size(MALLOC_CAP_8BIT);
  bool go = true, look = false;
  if (sonos::eventWaits()) {
    if (memory > 16000) { readEvents(); look = true; }
    else if (coming.ahead) go = false;      // no memory to read it now
  }
  {
    Guard g;
    if (state.skip.place() != coming.place) { look = true; coming.place = state.skip.place(); }
  }
  if (go && look) {
    std::string name;
    if (memory < 8000) go = false;
    else {
      makePlan();
      if (!shownCover(name)) go = false;    // its name comes first
      else if (name != coming.name) {
        coming.ahead = true;
        go = coverShown() && covers::kept(coming.name);
      }
    }
  }
  if (go) { Guard g; go = state.commands.empty() && !state.volumeTurn && state.volumeSet < 0 && !state.shuffleTurned && !state.skip.due(millis()); }
  if (!go) coming.dropped = true;
  return go;
}

static size_t httpRead(void* ctx, uint8_t* buf, size_t n) {
  Http* h = (Http*)ctx;
  if (!coverWanted()) return 0;
  return buf ? h->read(buf, n) : h->skip(n);
}

// The rows of a cover from the network: onto the screen, and into the store.
static bool coverRow(void*, int x, int y, int w, int h, const uint16_t* px) {
  for (int i = 0; i < h && x == ui::ART_X; i++) covers::row(y - ui::ART_Y + i, w, px + i * w);
  return coming.ahead || paint(coming.epoch, x, y, w, h, px);
}

struct Cover {
  std::string from;        // who was asked: "speaker", or the picture server's name
  int http = -1, decode = -9;
  bool settled = false;    // drawn, or it cannot be drawn however often it is asked for
};

// Asks a picture server on the internet. Plain http first, where the server allows it: a secure
// connection costs this board some 40 KB of memory and a second or two, and a cover is no secret.
static int webCover(Http& h, const std::string& url) {
  static std::string secureOnly;            // the last server that wanted https
  text::Url u;
  if (!text::splitUrl(url, u)) return -1;
  if (u.secure && u.port == 443 && u.host != secureOnly) {
    int status = h.get("http://" + u.host + u.path, 4000);
    if (status == 200 && !h.secure()) return status;
    if (coming.dropped) return -1;
    secureOnly = u.host;
    if (status == 200) return status;       // it sent us on to https, and that worked
  }
  return h.get(url, 8000);
}

// Fetches the cover of a track and keeps it. Draws it too, unless it is for a later track.
static Cover fetchCover(const std::string& speaker, const sonos::Track& t, bool ahead, int epoch) {
  Cover c;
  Http h;
  coming.name = coverName(t);
  coming.ahead = ahead;
  coming.epoch = epoch;
  coming.until = millis() + 15000;
  { Guard g; coming.place = state.skip.place(); }
  coming.dropped = false;
  h.waitWhile(coverWanted);
  bool web = arturl::isWeb(t.artPath);
  if (web) h.keepOpen(true);                // another way of asking goes over the same connection
  for (int attempt = 0;; attempt++) {
    if (!web) {
      c.from = "speaker";
      c.http = h.request(speaker, 1400, "GET", t.artPath, "", "", 5000);
    } else {
      std::string url = arturl::sized(t.artPath, ui::ART_SIZE, attempt);
      if (url.empty()) { c.settled = true; return c; }    // asked in every way there is: the album name stays
      c.from = text::urlHost(url);
      c.http = webCover(h, url);
      if (c.http < 0) return c;             // not reached: later again
    }
    if (c.http == 200) {
      covers::start(coming.name);
      c.decode = art::drawJpeg(httpRead, &h, coverRow, nullptr, ui::ART_X, ui::ART_Y, ui::ART_SIZE);
      if (c.decode == 0) covers::finish();
    }
    if (!web) { c.settled = c.http == 200 && (c.decode == 0 || c.decode == 7 || c.decode == 8); return c; }
    if (c.decode == 0) { c.settled = true; return c; }
    if (c.http == 200 && c.decode < 3) return c;          // stopped or cut off on the way (1, 2), or no memory (-1)
    h.finish();                             // refused, or in a form that cannot be drawn: ask another way
  }
}

// The plain square a screen starts with, over a cover that is not of this album.
static void wipeCover(int epoch) {
  if (epoch != paintedEpoch) {              // no cover there, but maybe an icon: that stays
    Guard g;
    if (state.track.icon != sonos::Icon::NONE) return;
  }
  uint16_t row[ui::ART_SIZE];
  for (uint16_t& p : row) p = gfx::SURFACE;
  for (int y = 0; y < ui::ART_SIZE; y++)
    if (!board::pushArt(epoch, ui::ART_X, ui::ART_Y + y, ui::ART_SIZE, 1, row)) return;
}

// Brings the cover on the screen up to date: from those kept, or else from the network. With that
// done it gets in the others that are to be kept, one at a time.
static void tendCovers(const std::string& speaker) {
  static int tries = 0, triedEpoch = -1;    // of this track's cover
  static uint32_t again = 0;                // when to ask for it once more
  static std::string tried;
  static std::string missing;               // the same for one of the others
  static int missed = 0;
  static uint32_t missingAgain = 0;
  auto givenUp = [](const std::string& name) {
    for (const std::string& h : hopeless)
      if (h == name) return true;
    return false;
  };
  makePlan();
  bool skipping;
  { Guard g; skipping = state.skip.place(); }
  if (skipping && fillQueue(speaker, true)) return;       // the names of the songs come before their covers
  if (!coverShown()) {
    sonos::Track t;
    { Guard g; t = app::shownTrack(); }
    std::string name = coverName(t);
    int epoch = app::artOn(ui::PLAYING);
    if (epoch < 0) return;
    if (name.empty()) {
      if (epoch == drawnEpoch || epoch == paintedEpoch) wipeCover(epoch);          // a new screen starts plain
      drawnEpoch = epoch;
      drawnName = name;
      return;
    }
    if (name != tried || epoch != triedEpoch) { tried = name; triedEpoch = epoch; tries = 0; }
    if (tries && (int32_t)(millis() - again) < 0) { fillQueue(speaker, false); return; }
    uint32_t began = millis();
    ble::quiet(true);                       // with the radio shared a cover takes twice as long to come in
    Cover c = fetchCover(speaker, t, false, epoch);
    ble::quiet(false);
    int took = (int)(millis() - began);
    bool turned = coming.ahead;             // another track is on the screen by now
    LOG("[art] %s: http %d, decode %d, %d ms, try %d%s\n", c.from.c_str(), c.http, c.decode, took, tries + 1,
        coming.dropped ? ", dropped" : turned ? ", kept" : c.settled ? "" : ", again later");
    if (turned || coming.dropped) return;   // go on with what it made room for
    { Guard g; state.coverFrom = c.from; state.coverHttp = c.http; state.coverDecode = c.decode; state.coverMs = took; }
    // Not drawn, but another try may do it: the speaker can be slow with a new cover, and a
    // connection can drop. Ask again, soon at first, then less often.
    if (c.settled || ++tries >= 10) {
      if (c.decode != 0) wipeCover(epoch);
      drawnEpoch = epoch;
      drawnName = name;
      tries = 0;
    } else {
      again = millis() + (tries < 6 ? 250u << tries : 15000u);
    }
    return;
  }

  if (fillQueue(speaker, false) || !covers::room() || (missed && (int32_t)(millis() - missingAgain) < 0)) return;
  for (int which : plan) {
    sonos::Track t;                         // a copy: the plan can change while its cover loads
    if (!planned(which, t)) continue;
    std::string name = coverName(t);
    if (name == drawnName || covers::have(name) || givenUp(name)) continue;
    if (name != missing) { missing = name; missed = 0; }
    uint32_t began = millis();
    Cover c = fetchCover(speaker, t, true, 0);
    if (c.decode == 0) missed = 0;
    else if (!coming.dropped) {
      missingAgain = millis() + 1500;
      if (c.settled || ++missed >= 3) { hopeless.push_back(name); missed = 0; }
    }
    int ready = 0;
    for (int q : plan) ready += planned(q, t) && covers::have(coverName(t));
    LOG("[art] ahead, %s: http %d, decode %d, %d ms%s; %d of %d ready\n", c.from.c_str(), c.http, c.decode, (int)(millis() - began),
        coming.dropped ? ", dropped" : "", ready, (int)plan.size());
    return;
  }
}

static TaskHandle_t netHandle;

// Sends the speaker to the song on the screen once Next and Previous are left alone, or `atOnce`, before
// another command. True when it was sent.
static bool sendSkip(const std::string& speaker, bool atOnce) {
  int place = 0;
  {
    Guard g;
    uint32_t now = millis();
    state.skip.plays(state.track.number, now);
    if (!state.trackValid) state.skip.stop();
    if (atOnce || state.skip.due(now)) place = state.skip.take(state.track.number, now);
    if (place) restsAt = state.transport == 2 ? place : 0;
  }
  if (!place) return false;
  // It answers when it has found the song. Until then one can go on from there.
  bool ok = sonos::toSong(speaker, place, []() { makePlan(); coverShown(); return true; });
  LOG("[sonos] to song %d: %s\n", place, ok ? "done" : "refused");
  if (!ok) { Guard g; state.skip.refused(place); }
  return true;
}

// Passes on that shuffle was turned on or off. True when the speaker was asked.
static bool sendShuffle(const std::string& speaker) {
  bool on, changed;
  // Next was tapped, and the speaker is not sent there yet: that place counts in the order the songs have now.
  auto ahead = []() { return state.skip.due(millis() + songs::Skip::SETTLE); };
  {
    Guard g;
    if (!state.shuffleTurned || ahead()) return false;       // sendSkip() comes first, on the next pass
    state.shuffleTurned = false;
    on = state.shuffle;
  }
  bool ok = sonos::shuffle(speaker, on, changed);
  LOG("[sonos] shuffle %s: %s\n", on ? "on" : "off", !ok ? "refused" : changed ? "done" : "it was already");
  if (changed) {                            // every song may have another place in the queue now
    if (restsAt) restsAt = ANY;
    heard.next = sonos::Track();
    heard.queueFor = -1;
    heard.changed = true;
  }
  Guard g;
  if (changed) {
    state.songs.clear();
    state.songsRight = false;
    if (state.skip.place()) {               // gone to in the old order. The speaker is at that song, so it stays on the screen
      if (!ahead() && !state.skipped.title.empty()) { state.track = state.skipped; state.trackAt = millis(); }
      state.skip.stop();
    }
  }
  // A queue that did not do it plays on as it did, and that is what is shown. Other music has no order: the
  // next card gets what was chosen.
  if (!ok && !state.shuffleTurned && state.order != sonos::NOT_QUEUED)
    state.shuffle = state.order == sonos::ORDER_UNKNOWN ? !on : state.order == sonos::MIXED;
  return true;
}

// When the speaker last told its volume, or was given one; 0 when it should be asked. Network task only.
static uint32_t volumeAt = 0;

// Passes on what the knob was turned since the last time, or the volume chosen in the app, in one request
// however fast it went.
static void sendVolume(const std::string& speaker) {
  static uint32_t sentAt = 0;
  int change, level;
  {
    Guard g;
    change = state.volumeTurn;
    level = state.volumeSet;
    state.volumeTurn = 0;
    state.volumeSet = -1;
  }
  if (!change && level < 0) return;
  const bool first = !sentAt || millis() - sentAt > 3000;
  int volume = level < 0 ? -1 : constrain(level + change, 0, 100);        // the knob was turned after it was chosen
  bool ok = level < 0 ? sonos::turnVolume(speaker, change, first, volume) : sonos::setVolume(speaker, volume, first);
  sentAt = millis() | 1;
  volumeAt = ok ? sentAt : 0;
  LOG("[volume] %s, %+d: now %d\n", level < 0 ? "knob" : "app", change, ok ? volume : -1);
  Guard g;
  if (state.volumeSet >= 0) return;                                       // another one was chosen meanwhile
  state.volume = ok ? constrain(volume + state.volumeTurn, 0, 100) : -1;  // it may have been turned on meanwhile
  state.roomVolume = state.volume;
  if (!ok) state.volumeUntil = 0;
}

// The volume for the app. Nothing here needs it, and it changes without a word when somebody uses the Sonos
// app: so it is looked up every five seconds, but only while somebody asks for the status.
static void readVolume(const std::string& speaker) {
  static std::string of;
  {
    Guard g;
    if (!state.statusAt || (int32_t)(millis() - state.statusAt) > 8000) return;
    if (state.volumeTurn || state.volumeSet >= 0) return;
  }
  if (speaker == of && volumeAt && millis() - volumeAt < 5000) return;
  int volume = -1;
  bool ok = sonos::groupVolume(speaker, volume);
  of = speaker;
  volumeAt = millis() | 1;
  Guard g;
  if (ok && !state.volumeTurn && state.volumeSet < 0) state.roomVolume = volume;
}

static void netTask(void*) {
  uint32_t lastRooms = 0, lastPoll = 0, lastGroup = 0, quickUntil = 0;
  uint32_t roomsEvery = 5000;
  std::string groupId, groupOf;             // the group the room was in when it was last asked
  std::string askedRoom;                    // the room the last answer was about
  std::string albumOf;                      // the speaker that state.playedFrom is about
  int failures = 0;
  bool forceRooms = true, roomsOk = false;
  if (covers::begin(ui::ART_SIZE)) LOG("[art] room for %d covers\n", covers::room());
  for (;;) {
    if (updater::active()) { delay(250); continue; }        // leave the memory and the radio to the update
    bool up;
    std::string me;
    { Guard g; up = state.wifiUp; me = state.ip; }
    if (!up) {
      { Guard g; state.skip.stop(); state.volumeSet = -1; state.shuffleTurned = false; }       // not minutes later, when nobody thinks of it any more
      delay(250);
      forceRooms = true;
      continue;
    }

    // The list of rooms is long (20 KB in a large home), so it is not asked for often. In between
    // the room's speaker says whether its group changed. After a miss soon again, then less often.
    if (heard.regrouped) {
      heard.regrouped = false;
      if (millis() - lastRooms > 5000) forceRooms = true;
    }
    if (forceRooms || millis() - lastRooms > roomsEvery) {
      bool ok = refreshRooms();
      roomsEvery = ok ? 600000 : roomsOk ? 5000 : roomsEvery < 30000 ? roomsEvery * 2 : 30000;
      roomsOk = ok;
      lastRooms = millis();
      forceRooms = false;
      groupOf.clear();
    }

    std::vector<app::Cmd> cmds;
    { Guard g; cmds.swap(state.commands); }
    sonos::Room room;
    bool hasRoom = currentRoom(room);
    if (hasRoom && room.uuid != askedRoom) {                // another one: ask at once
      askedRoom = room.uuid;
      heard.played.clear();
      heard.next = sonos::Track();
      heard.queueFor = -1;
      heard.changed = true;
      restsAt = 0;
      volumeAt = 0;
      Guard g;
      state.roomVolume = -1;
      state.songs.clear();
      state.songsRight = false;
      state.songCount = 0;
      heard.checkAt = millis() | 1;
    }
    if (hasRoom && room.coordinatorIp != albumOf) {
      albumOf = room.coordinatorIp;
      forgetAlbum();
    }
    bool acted = !cmds.empty(), key = false;
    for (const app::Cmd& c : cmds) key = key || c.type == app::CMD_TRANSPORT;
    { Guard g; key = key || state.shuffleTurned; }
    if (!hasRoom) { Guard g; state.skip.stop(); state.volumeSet = -1; state.shuffleTurned = false; }
    else if (sendSkip(room.coordinatorIp, key)) acted = true;           // first: Play, Pause and shuffle are for the song on the screen
    for (const app::Cmd& c : cmds) {
      if (c.type == app::CMD_REFRESH_ROOMS) forceRooms = true;
      else if (c.type == app::CMD_PLAY_CARD && hasRoom) playCard(room, me, c.arg);
      else if (c.type == app::CMD_PLAY_LINK || c.type == app::CMD_PLAY_CARD) playLink(c.arg);
      else if (c.type == app::CMD_PLAY_IF_QUIET) {
        sonos::Track t;
        int s = hasRoom ? sonos::status(room.coordinatorIp, t, true) : -1;
        if (s == 1 || s == 3) LOG("[nfc] the room plays already: the card starts nothing\n");
        else playLink(c.arg);
      }
      else if (c.type == app::CMD_TRANSPORT && hasRoom) {
        if (c.arg == "Next" || c.arg == "Previous") { Guard g; restsAt = state.transport == 2 ? ANY : 0; }
        sonos::command(room.coordinatorIp, c.arg.c_str());
      }
    }

    if (hasRoom) {
      if (sendShuffle(room.coordinatorIp)) acted = true;
      sendVolume(room.coordinatorIp);
      if (!failures) readVolume(room.coordinatorIp);
    }

    // The speaker says by itself what changes. As long as that works it is asked only now and then,
    // which leaves the radio free for covers. Where it does not, it is asked every second.
    bool told = false;
    if (hasRoom) {
      told = sonos::keepEvents(room.coordinatorIp, me);
      readEvents();
      if (heard.missedAt && millis() - heard.missedAt > 2500) {
        LOG("[events] a change came without one\n");
        heard.missedAt = 0;
        sonos::dropEvents();
        told = false;
      }
      if (!told) {
        forgetAlbum();
        Guard g;
        state.order = sonos::ORDER_UNKNOWN;      // it can change without a word
      }
      askSource(room.coordinatorIp);
    }
    if (acted) {
      if (told) heard.checkAt = (millis() + 700) | 1;
      else {
        delay(250);                         // let the speaker settle before asking what it is doing
        quickUntil = millis() + 4000;
      }
    }
    if (hasRoom && roomsOk && (room.uuid != groupOf || millis() - lastGroup > 60000)) {
      std::string id;
      lastGroup = millis();
      if (sonos::group(room.ip, id)) {
        if (room.uuid == groupOf && id != groupId) forceRooms = true;
        groupOf = room.uuid;
        groupId = id;
      }
    }

    // While events come, every five seconds, to stay right about the place in the track; sooner when
    // it should have ended. Without them every second while music plays, and more often when a new
    // track is due: after a command, and in the last two seconds of the one that plays. Less often
    // when nothing plays, while a phone is linked over Bluetooth, which needs the radio too, and
    // when the speaker does not answer.
    bool busy, soon, over, plays;
    {
      Guard g;
      plays = state.transport == 1;
      busy = state.transport == 1 || state.transport == 3 || state.loadingUntil;
      int left = state.track.duration - positionNow(millis());
      over = state.transport == 1 && state.track.duration > 0 && left <= 0;
      soon = (int32_t)(quickUntil - millis()) > 0 ||
             (state.transport == 1 && state.track.duration > 0 && left <= 2 && millis() - state.trackAt < 4000);
    }
    uint32_t pollEvery;
    if (failures) pollEvery = 1000u << (failures < 3 ? failures - 1 : 2);
    else if (told) pollEvery = over ? 1000 : busy ? 5000 : 10000;
    else if (soon) pollEvery = 350;
    else pollEvery = ble::connected() ? 1500 : busy ? 1000 : 2000;
    if (hasRoom && (millis() - lastPoll >= pollEvery || due(heard.checkAt) || (!told && acted))) {
      lastPoll = millis();
      heard.checkAt = 0;
      sonos::Track track;
      // Right after a pause the position has moved as well since the last look: only while the music
      // is known to play does that say that it goes on.
      int t = sonos::status(room.coordinatorIp, track, !plays || acted);
      if (t >= 0) {
        failures = 0;
        t = shownAs(t, track);
        nameTrack(track);
        heard.lastAnswer = millis();
        if (track.follows) heard.regrouped = true;          // another speaker leads now
        bool other;
        { Guard g; other = track.title != state.track.title || track.number != state.track.number; }
        if (other) forgetAlbum();           // it can be of another album: the event about it says
        Guard g;
        // The speaker counts whole seconds. One less than the screen shows is the same moment.
        bool same = t == 1 && state.transport == 1 && track.title == state.track.title && track.number == state.track.number;
        if (same && positionNow(heard.lastAnswer) == track.position + 1) track.position++;
        if (told && !heard.missedAt && (track.title != state.track.title || t != state.transport)) heard.missedAt = heard.lastAnswer | 1;
        state.transport = t;
        // No song yet while an album loads: the one before stays on the screen until there is.
        if (!track.title.empty() || !state.loadingUntil || due(state.loadingUntil)) {
          state.track = track;
          state.trackAt = heard.lastAnswer;
          state.trackValid = !track.title.empty();
        }
        if (t == 1) state.loadingUntil = 0;
      } else {
        if (++failures % 3 == 0) forceRooms = true;       // the speaker may have a new address or a new group
        // A bad moment on the radio is no reason to clear the screen and load the cover again.
        if (millis() - heard.lastAnswer > 30000) { Guard g; state.trackValid = false; }
      }
    }

    if (hasRoom && app::uiScreen.load() == ui::PLAYING) tendCovers(room.coordinatorIp);
    delay(15);
  }
}

// ---------------------------------------------------------------- card reader task

static std::string hex(const uint8_t* d, uint8_t n) {
  static const char* digits = "0123456789ABCDEF";
  std::string o;
  for (uint8_t i = 0; i < n; i++) {
    if (i) o += ' ';
    o += digits[d[i] >> 4];
    o += digits[d[i] & 15];
  }
  return o;
}

// `lyingThere`: it was on the pad when the device started. That starts no game: after a power cut or
// a change of the settings somebody may be in the middle of one. Music only starts in a quiet room.
// Returns false when the card should be read again on the next pass.
static bool onCard(const uint8_t* uid, uint8_t n, bool lyingThere) {
  bool armed;
  std::string link, what;
  {
    Guard g;
    state.cardPresent = true;
    state.cardUid = hex(uid, n);
    state.cardLink.clear();
    armed = state.writeArmed;
    link = state.writeLink;
    what = state.writeWhat;
  }
  if (armed) {
    int used = 0, capacity = 0;
    nfc::Result r = nfc::writeCard(zapmsg::isGame(link), link, used, capacity);
    LOG("[nfc] card %s write %d (%d of %d bytes)\n", hex(uid, n).c_str(), (int)r, used, capacity);
    std::string head, line;
    if (r == nfc::OK) { head = "Card written."; line = std::to_string(used) + " of " + std::to_string(capacity) + " bytes"; }
    else if (r == nfc::TOO_SMALL) { head = "Card too small."; line = "Needs " + std::to_string(used) + " bytes, holds " + std::to_string(capacity); }
    else if (r == nfc::NOT_SUPPORTED) { head = "Card not supported."; line = "Use NTAG213, 215 or 216"; }
    else { head = "Write failed."; line = "Hold the card still, then try again"; }
    {
      Guard g;
      state.writeState = (r == nfc::OK) ? "done" : "failed";
      state.writeMessage = head + " " + line;
      if (r == nfc::OK) { state.writeArmed = false; state.cardLink = link; }
    }
    app::message(r == nfc::OK, r == nfc::OK ? "Done" : "Failed", head, r == nfc::OK ? what : line, r == nfc::OK ? line : "");
    return true;
  }
  ndef::Kind kind;
  nfc::Result r = nfc::readCard(kind, link);
  LOG("[nfc] card %s read %d, %s %s\n", hex(uid, n).c_str(), (int)r, nfc::effort().c_str(), link.c_str());
  if (r == nfc::FAILED) return false;                 // still moving, or hard to hear: try again
  app::Use use;
  { Guard g; use = state.use; }
  if (r == nfc::OK && kind == ndef::TEXT && use == app::USE_MUSIC) r = nfc::EMPTY;      // some text, nothing to play
  if (r == nfc::OK) {
    sharelink::Item it;
    { Guard g; state.cardLink = link; }
    bool music = kind == ndef::LINK && sharelink::parse(link, it);
    if (kind != ndef::LINK) {
      if (use == app::USE_MUSIC) app::message(false, "Card", "This is a game card.", "Games are off in the settings.");
      else if (!lyingThere) app::startGame(link);
    } else if (music && use == app::USE_GAMES) {
      app::message(false, "Card", "This is a music card.", "Music is off in the settings.");
    } else if (music) {
      bool again, goesOn;                             // tapped twice; the room has its music, as far as is known here
      {
        Guard g;
        state.gameFront = false;                      // a game that runs stays on, behind the music
        again = link == state.tappedLink;
        state.tappedLink.clear();
        goesOn = !again && state.trackValid && state.transport != 0 && sharelink::isAt(it, state.playedFrom);
        // No page in between: what is on the screen stays until the album is there.
        state.messageUntil = 0;
        if (!lyingThere) {
          state.toMusic = true;
          if (!goesOn) state.loadingUntil = (millis() + 8000) | 1;
        }
      }
      app::push(lyingThere ? app::CMD_PLAY_IF_QUIET : again ? app::CMD_PLAY_LINK : app::CMD_PLAY_CARD, link);
    } else {
      app::message(false, "Card", "Link not recognised.", link.substr(0, 30));
    }
  } else if (r == nfc::EMPTY) {
    app::message(false, "Card", "This card is blank.", "Program it from the app");
  } else {
    app::message(false, "Card", "Card not supported.", "Use NTAG213, 215 or 216");
  }
  return true;
}

// The music goes on without its card. `lay`: it was there for a while, not only tapped. After a tap the
// next one starts the album over.
static void cardLifted(bool lay) {
  {
    Guard g;
    if (!lay) state.tappedLink = state.cardLink;
    state.cardPresent = false;
    state.cardUid.clear();
    state.cardLink.clear();
  }
  LOG("[nfc] card lifted%s\n", lay ? "" : " after a tap");
}

static void nfcTask(void*) {
  bool ok = nfc::begin();
  LOG("[nfc] PN532 %s\n", ok ? "found" : "not answering on I2C 0x24");
  { Guard g; state.nfcOk = ok; }
  uint8_t last[10], lastLen = 0;
  const uint32_t LIFTED = 1000;                // ms without a sign of it. A card can be missed now and then where it lies
  const uint32_t LAY = 3000;                   // ms on the pad from which on it was put there, not tapped
  bool there = false, held = false;            // a card is on the pad; and it was read
  uint32_t readAt = 0, seenAt = 0, countedAt = 0;
  int looks = 0, failures = 0, seen = 0, counted = 0;
  bool lying = false;                          // the card was there when the device started
  for (;;) {
    if (updater::active()) { delay(250); continue; }
    if (!ok) {
      delay(3000);
      ok = nfc::begin();
      Guard g;
      state.nfcOk = ok;
      continue;
    }
    uint8_t uid[10], n = 0;
    bool now = nfc::present(uid, n);
    if (looks < 3) { looks++; lying = lying || now; }          // three looks: the reader can miss a card once
    if (now) {
      there = true;
      seenAt = millis();
      bool same = held && n == lastLen && memcmp(uid, last, n) == 0;
      if (!same) {
        if (onCard(uid, n, lying)) {
          held = true;
          readAt = seenAt;
          failures = 0;
          lastLen = n;
          memcpy(last, uid, n);
          looks = 3;                           // whatever comes after this one was put there
          lying = false;
        } else {
          held = false;
          // It is there but cannot be read: say so once, and go on trying.
          if (++failures == 3) app::message(false, "Card", "Card not read.", "Lift it and put it down again.");
        }
      }
    } else if (there && millis() - seenAt > LIFTED) {          // lifted off the pad
      cardLifted(held && seenAt - readAt >= LAY);
      there = held = lying = false;
      failures = 0;
      lastLen = 0;
    }
    // How well a card is heard where it lies, for whoever reads the serial log.
    if (there) {
      if (!counted) countedAt = millis();
      counted++;
      seen += now;
    }
    if (counted && (!there || millis() - countedAt >= 15000)) {
      LOG("[nfc] card seen in %d of %d looks\n", seen, counted);
      seen = counted = 0;
    }
    delay(80);
  }
}

// ---------------------------------------------------------------- screen task (loop)

// What lies over the usual screens: the menu, a page of it, or the list of rooms.
enum class Page : uint8_t { NONE, MENU, BRIGHTNESS, USE_FOR, WIFI, ROOMS };
static Page page = Page::NONE;
static Page under = Page::NONE;       // where Back goes from there
static uint32_t pageUsed = 0;         // the last touch or turn: left alone, the page closes
static bool wifiAsked = false;        // the setup network is open because the menu was asked for it

static void openPage(Page p) {
  under = page == Page::MENU && p != Page::MENU ? Page::MENU : Page::NONE;
  page = p;
  if (p == Page::ROOMS) app::push(app::CMD_REFRESH_ROOMS);
}

// The rows of the menu or one of its pages. The caller holds the lock.
static void buildMenu(ui::Model& m, const app::State& s) {
  static const char* const uses[] = {"Music", "Games", "Both"};
  static const char* const levels[] = {"High", "Medium", "Low", "Night"};
  m.menu.clear();
  m.menuFoot.clear();
  if (page == Page::BRIGHTNESS) {
    m.menuTitle = "Brightness";
    for (int i = 0; i < 4; i++) m.menu.push_back({(ui::Item)(ui::I_BRIGHT_HIGH + i), levels[i], "", (int)s.brightness == i});
  } else if (page == Page::USE_FOR) {
    m.menuTitle = "Use for";
    for (int i = 0; i < 3; i++) m.menu.push_back({(ui::Item)(ui::I_FOR_MUSIC + i), uses[i], "", (int)s.use == i});
    m.menuFoot = {"A change restarts the Tap Deck."};
  } else if (page == Page::WIFI) {
    m.menuTitle = "Wi-Fi";
    m.menu.push_back({ui::I_NEW_WIFI, "New network", "", false});
    m.menuFoot = {"Restarts, then waits for your phone on " AP_NAME "."};
  } else {
    m.menuTitle = "Menu";
    if (!m.gamesOnly) m.menu.push_back({ui::I_ROOM, "Room", s.roomName.empty() ? "Choose" : s.roomName, false});
    // Not while a line-in or a station plays: there is no order in those.
    if (!s.roomUuid.empty() && !m.gamesOnly && !(s.trackValid && s.track.source != sonos::QUEUE))
      m.menu.push_back({ui::I_SHUFFLE, "Shuffle", s.shuffle ? "On" : "Off", false});
    if (m.otherRuns && s.gameFront) m.menu.push_back({ui::I_MUSIC, "Show music", s.track.title, false});
    else if (m.otherRuns) m.menu.push_back({ui::I_GAME, "Show game", s.gameTitle, false});
    m.menu.push_back({ui::I_BRIGHTNESS, "Brightness", levels[s.brightness], false});
    if (!s.mister.empty()) m.menu.push_back({ui::I_USE, "Use for", uses[s.use], false});     // games need its address
    m.menu.push_back({ui::I_WIFI, "Wi-Fi", s.ssid, false});
    m.menuFoot = {m.address, "Version " FW_VERSION};
  }
}

static void buildModel(ui::Model& m) {
  uint32_t now = millis();
  Guard g;
  const app::State& s = state;
  bool msg = s.messageUntil && (int32_t)(s.messageUntil - now) > 0;
  bool loading = s.loadingUntil && (int32_t)(s.loadingUntil - now) > 0;
  // A room is quiet for a moment before another album starts. The song before stays on the screen until
  // then, but where nothing played it is not brought back.
  static bool shown = false;
  const bool skipping = s.skip.place();
  bool music = s.trackValid && (s.transport != 0 || skipping || (loading && shown));
  shown = music;
  m.updatePercent = updater::percent();
  m.pairCode = ble::pairingCode();
  if (m.updatePercent >= 0) m.screen = ui::UPDATE;
  else if (!m.pairCode.empty()) m.screen = ui::PAIR;
  else if (s.apMode) m.screen = ui::SETUP;
  else if (!s.wifiUp && (!s.wifiLostAt || now - s.wifiLostAt > 10000)) m.screen = ui::BOOT;     // back within seconds: the music stays on the screen
  else if (msg) m.screen = ui::MESSAGE;
  else if (s.writeArmed) m.screen = ui::WRITE;
  else if (page != Page::NONE) m.screen = page == Page::ROOMS ? ui::ROOMS : ui::MENU;
  else if (s.gameOn && (s.gameFront || !music)) m.screen = ui::GAME;
  else if (music) m.screen = ui::PLAYING;
  else m.screen = ui::IDLE;

  m.gamesOnly = s.use == app::USE_GAMES;
  if (!s.wifiUp) { m.status = ui::ST_MUTED; m.statusText = "Connecting"; }
  else if (m.gamesOnly && !s.misterSeen) { m.status = ui::ST_MUTED; m.statusText = "No MiSTer"; }
  else if (m.gamesOnly) { m.status = s.nfcOk ? ui::ST_OK : ui::ST_ALERT; m.statusText = s.nfcOk ? "Ready" : "No reader"; }
  else if (!s.sonosSeen) { m.status = ui::ST_MUTED; m.statusText = "Searching"; }
  else if (s.roomUuid.empty()) { m.status = ui::ST_ALERT; m.statusText = "No room"; }
  else if (!s.nfcOk) { m.status = ui::ST_ALERT; m.statusText = "No reader"; }
  else if (loading) { m.status = ui::ST_MUTED; m.statusText = "Loading"; }
  else { m.status = ui::ST_OK; m.statusText = "Ready"; }

  m.room = m.gamesOnly ? s.mister : s.roomName;
  m.address = std::string(HOSTNAME ".local  ") + s.ip;
  m.apName = AP_NAME;
  m.apPage = "http://192.168.4.1";
  m.setupLeaves = wifiAsked;
  const sonos::Track& t = app::shownTrack();
  m.title = t.title.empty() && skipping ? "Song " + std::to_string(t.number) : t.title;
  m.artist = t.artist;
  m.album = t.album;
  m.position = skipping ? 0 : positionNow(now);
  m.duration = skipping && !t.duration ? 1 : t.duration;                // it has a beginning, whatever its length
  m.transport = skipping ? (s.transport == 1 || s.transport == 3 ? ui::RUNNING : ui::PAUSED) : loading ? ui::LOADING : s.transport == 1 ? ui::RUNNING : s.transport == 2 ? ui::PAUSED : s.transport == 3 ? ui::LOADING : ui::STOPPED;
  m.skips = t.source == sonos::QUEUE;
  if (m.screen == ui::PLAYING) {
    m.icon = (int)t.icon;
    if (t.source == sonos::LINE_IN && t.title != sonos::sourceLabel(sonos::LINE_IN)) m.source = sonos::sourceLabel(sonos::LINE_IN);
  }
  m.otherRuns = s.gameOn && music;
  m.stopSure = s.stopSureUntil && (int32_t)(s.stopSureUntil - now) > 0;
  if (m.screen == ui::GAME) {
    m.title = s.gameTitle;
    m.artist = s.gameSystem;
    m.album = "MiSTer";
    m.position = m.duration = 0;
  }
  m.volumeShown = s.volumeUntil && (int32_t)(s.volumeUntil - now) > 0;
  m.volume = s.volume;
  m.rooms.clear();
  m.roomSelected = -1;
  // This runs a hundred times a second: the list is copied only for the screen that shows it.
  if (m.screen == ui::ROOMS) {
    m.rooms.reserve(s.rooms.size());
    for (size_t i = 0; i < s.rooms.size(); i++) {
      m.rooms.push_back(s.rooms[i].name);
      if (s.rooms[i].uuid == s.roomUuid) m.roomSelected = (int)i;
    }
  }
  if (m.screen == ui::MENU) buildMenu(m, s);
  m.writeWhat = s.writeWhat;
  m.messageOk = s.messageOk;
  m.messageTag = s.messageTag;
  m.messageHead = s.messageHead;
  m.messageLine1 = s.messageLine1;
  m.messageLine2 = s.messageLine2;
}

void app::drawNow() {
  ui::Model m;
  buildModel(m);
  app::uiScreen.store(m.screen);
  ui::render(m, millis());
}

// A row of the menu was taken.
static void choose(ui::Item item) {
  switch (item) {
    case ui::I_ROOM: openPage(Page::ROOMS); break;
    case ui::I_BRIGHTNESS: openPage(Page::BRIGHTNESS); break;
    case ui::I_USE: openPage(Page::USE_FOR); break;
    case ui::I_WIFI: openPage(Page::WIFI); break;
    case ui::I_SHUFFLE: {                     // the menu stays open and shows it
      bool on;
      { Guard g; on = !state.shuffle; }
      app::setShuffle(on);
      break;
    }
    case ui::I_GAME:
    case ui::I_MUSIC: {
      page = Page::NONE;
      Guard g;
      state.gameFront = item == ui::I_GAME;
      break;
    }
    case ui::I_FOR_MUSIC:
    case ui::I_FOR_GAMES:
    case ui::I_FOR_BOTH: {
      app::Use use = (app::Use)(item - ui::I_FOR_MUSIC), now;
      std::string mister;
      { Guard g; now = state.use; mister = state.mister; }
      if (use != now) app::saveUse(use, mister);              // restarts
      page = Page::NONE;
      break;
    }
    case ui::I_BRIGHT_HIGH:
    case ui::I_BRIGHT_MEDIUM:
    case ui::I_BRIGHT_LOW:
    case ui::I_BRIGHT_NIGHT:                  // the page stays open: whoever finds it too dark takes another
      app::setBrightness((app::Brightness)(item - ui::I_BRIGHT_HIGH));
      break;
    case ui::I_NEW_WIFI:
      app::prefs.putBool("askWifi", true);                    // see setup()
      delay(200);
      ESP.restart();
      break;
  }
}

static void handle(const ui::Event& e) {
  switch (e.action) {
    case ui::A_TOGGLE: {
      bool playing;
      { Guard g; playing = state.transport == 1; setTransport(playing ? 2 : 1, millis()); }   // shown at once, the next poll confirms
      app::push(app::CMD_TRANSPORT, playing ? "Pause" : "Play");
      break;
    }
    case ui::A_NEXT: app::skip(1); break;
    case ui::A_PREV: app::skip(-1); break;
    case ui::A_SHOW_GAME:
    case ui::A_SHOW_MUSIC: { Guard g; state.gameFront = e.action == ui::A_SHOW_GAME; break; }
    case ui::A_STOP_GAME: {                   // a game is easily lost: only the second tap counts
      bool sure;
      {
        Guard g;
        uint32_t now = millis();
        sure = state.stopSureUntil && (int32_t)(state.stopSureUntil - now) > 0;
        state.stopSureUntil = sure ? 0 : (now + 3000) | 1;
      }
      if (sure) app::stopGame();
      break;
    }
    case ui::A_OPEN_ROOMS: openPage(Page::ROOMS); break;
    case ui::A_OPEN_MENU: {
      openPage(Page::MENU);
      Guard g;
      state.messageUntil = 0;                 // whoever wants the menu has read it
      break;
    }
    case ui::A_PICK_ITEM: choose((ui::Item)e.index); break;
    case ui::A_BACK:
      if (wifiAsked) ESP.restart();           // out of the setup network, back to the one it knows
      page = under;
      under = Page::NONE;
      break;
    case ui::A_CANCEL: app::cancelWrite(); break;
    case ui::A_PICK_ROOM: {
      std::string uuid;
      { Guard g; if (e.index >= 0 && e.index < (int)state.rooms.size()) uuid = state.rooms[e.index].uuid; }
      if (!uuid.empty()) app::selectRoom(uuid);
      page = Page::NONE;
      break;
    }
    default: break;
  }
}

static void startAccessPoint() {
  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_NAME);
  Guard g;
  state.apMode = true;
}

// The knob on the side: turning it is the volume, pressing it opens the menu. In a list it goes from row
// to row instead, and pressing takes one. True when it was used.
static bool readKnob(const ui::Model& m, uint32_t now) {
  const int PER_CLICK = 2;                    // of 100
  int steps;
  bool pressed;
  bool ok = knob::poll(steps, pressed);
  {
    Guard g;
    state.knobOk = ok;
    if (steps && !ui::isList(m) && state.wifiUp && !state.roomUuid.empty() && state.use != app::USE_GAMES) {
      bool shown = state.volumeUntil && (int32_t)(state.volumeUntil - now) > 0;
      if (!shown) state.volume = -1;          // it may have been changed elsewhere: the speaker says what it is
      state.volumeTurn = constrain(state.volumeTurn + steps * PER_CLICK, -40, 40);
      if (state.volume >= 0) state.volume = constrain(state.volume + steps * PER_CLICK, 0, 100);
      state.volumeUntil = (now + 2000) | 1;
    }
  }
  handle(ui::knob(m, steps, pressed));
  return steps || pressed;
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);           // USB serial: do not wait when no computer is listening
#endif
  LOG("\n" DEVICE_NAME " " FW_VERSION "\n");
  app::stateLock = xSemaphoreCreateMutex();
  board::begin();
  app::prefs.begin("tapdeck", false);
  int level = app::prefs.getInt("brightness", app::BRIGHT_HIGH);
  if (level >= app::BRIGHT_HIGH && level <= app::BRIGHT_NIGHT) state.brightness = (app::Brightness)level;
  board::backlight(app::backlights[state.brightness]);
  state.roomUuid = app::prefs.getString("room", "").c_str();
  state.roomName = app::prefs.getString("roomName", "").c_str();
  state.ssid = app::prefs.getString("ssid", "").c_str();
  savedSpeakers = app::prefs.getString("speakers", "").c_str();
  std::string pass = app::prefs.getString("pass", "").c_str();
  state.mister = app::prefs.getString("mister", "").c_str();
  std::string host;
  uint16_t port;
  int use = app::prefs.getInt("use", app::USE_MUSIC);
  if ((use == app::USE_GAMES || use == app::USE_BOTH) && zapmsg::address(state.mister, host, port)) state.use = (app::Use)use;

  ui::Model m;
  buildModel(m);
  ui::render(m, millis());

  WiFi.persistent(false);
  WiFi.setHostname(HOSTNAME);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  // A home with several access points has one name on all of them. Join the one heard best: the
  // first one found may be rooms away, and it then answers slowly or turns the device down.
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  WiFi.onEvent([](arduino_event_id_t e, arduino_event_info_t info) {
    if (e == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) LOG("[wifi] not joined, reason %d\n", (int)info.wifi_sta_disconnected.reason);
  });
  wifiAsked = !state.ssid.empty() && app::prefs.getBool("askWifi", false);
  if (wifiAsked) app::prefs.remove("askWifi");      // once: the next start joins the network as always
  if (state.ssid.empty() || wifiAsked) {
    startAccessPoint();
  } else {
    WiFi.begin(state.ssid.c_str(), pass.c_str());
  }
  app::webBegin();
  ble::begin();
  if (state.use != app::USE_GAMES) xTaskCreatePinnedToCore(netTask, "net", 12 * 1024, nullptr, 1, &netHandle, 0);
  if (state.use != app::USE_MUSIC) games::begin();
  xTaskCreatePinnedToCore(nfcTask, "nfc", 4608, nullptr, 1, nullptr, 1);
}

void loop() {
  static uint32_t bootAt = millis();
  static bool mdnsOn = false;
  uint32_t now = millis();
  radio::steady(ble::connected());

  static bool confirmed = false;              // up and drawing for 15 s: this version works
  if (!confirmed && now > 15000) { confirmed = true; updater::confirmRunning(); }

  // Wi-Fi: join, or open the setup network after 25 s without one
  bool connected = WiFi.status() == WL_CONNECTED;
  bool ap, known;
  {
    Guard g;
    ap = state.apMode;
    known = !state.ssid.empty();
    if (connected != state.wifiUp) {
      state.wifiUp = connected;
      if (!connected) state.wifiLostAt = now ? now : 1;
      state.ip = connected ? WiFi.localIP().toString().c_str() : "";
      LOG("[wifi] %s %s\n", connected ? "joined, address" : "lost", state.ip.c_str());
    }
  }
  if (connected && ap) {                      // joined after all: close the setup network
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    Guard g;
    state.apMode = false;
  }
  if (!connected && !ap && now - bootAt > 25000) startAccessPoint();
  // After some refusals the Wi-Fi library stops trying by itself. Ask again every 15 s.
  static uint32_t lastJoin = 0;
  if (connected) lastJoin = now;
  else if (known && !wifiAsked && !updater::active() && now - lastJoin > 15000) { lastJoin = now; WiFi.reconnect(); }
  if (connected && !mdnsOn) {
    mdnsOn = MDNS.begin(HOSTNAME);
    if (mdnsOn) MDNS.addService("http", "tcp", 80);
  }

  // A line every 15 s for whoever reads the serial log: memory and how well the radio is heard.
  static uint32_t lastHealth = 0;
  if (now - lastHealth >= 15000) {
    lastHealth = now;
    LOG("[health] memory %u free, %u at worst, %u in one piece, %u of the network's stack, %u of the games'; wifi %d dBm on channel %d, power %+d, calibration %d; bluetooth %s\n",
        (unsigned)heap_caps_get_free_size(MALLOC_CAP_8BIT), (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_8BIT),
        (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT), netHandle ? (unsigned)uxTaskGetStackHighWaterMark(netHandle) : 0, games::stackLeft(),
        connected ? (int)WiFi.RSSI() : 0, (int)WiFi.channel(), radio::correction(), radio::calibration(), ble::connected() ? "linked" : "waiting");
  }

  // one missed reading does not count as lifting the finger
  static int lastX = 0, lastY = 0, misses = 3;
  int x = 0, y = 0;
  bool down = board::touch(x, y);
  if (down) { lastX = x; lastY = y; misses = 0; }
  else if (misses < 3 && ++misses < 3) { down = true; x = lastX; y = lastY; }
  {
    Guard g;
    if (state.toMusic) page = Page::NONE;
    state.toMusic = false;
  }
  ui::Model m;
  buildModel(m);
  if (down && m.screen == ui::MESSAGE) { Guard g; state.messageUntil = 0; }   // a tap dismisses a message
  handle(ui::touch(m, down, x, y));
  bool turned = !updater::active() && readKnob(m, now);
  if (down || turned) pageUsed = now;
  else if (page != Page::NONE && now - pageUsed > 30000) page = Page::NONE;      // back to what plays

  app::uiScreen.store(m.screen);
  ui::render(m, now);
  app::webLoop();
  delay(8);
}
