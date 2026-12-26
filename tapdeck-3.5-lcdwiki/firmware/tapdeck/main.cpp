// Tap Deck - tap an NFC card, the album plays on Sonos; the screen shows what is playing.
// The board is described in config.h and driven in board.cpp.
//
// Four tasks share app::state:
//   loop()    screen, touch, web API
//   netTask   Sonos: rooms, commands, now playing, album cover
//   nfcTask   card reader
//   ble       Bluetooth link to the app (ble.cpp)
#include <Arduino.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WiFi.h>

#include <atomic>

#include "app.h"
#include "art.h"
#include "ble.h"
#include "board.h"
#include "config.h"
#include "gfx.h"
#include "http.h"
#include "nfc.h"
#include "sharelink.h"
#include "ui.h"
#include "updater.h"

// Stack sizes here and in setup() leave more than twice what the tasks were seen to use (the
// [health] line helped measure it). On the board without extra memory, Bluetooth leaves the heap
// little room, and every kilobyte kept back for a stack is one the room list cannot have.
// build_opt.h (2.8" board only) trims Bluetooth for the same reason: one phone at a time, no scanning.
SET_LOOP_TASK_STACK_SIZE(12 * 1024);

#define LOG(...) Serial.printf(__VA_ARGS__)

namespace app {

State state;
static SemaphoreHandle_t stateLock;
static Preferences prefs;
static std::atomic<int> uiScreen{ui::BOOT};

void lock() { xSemaphoreTake(stateLock, portMAX_DELAY); }
void unlock() { xSemaphoreGive(stateLock); }

void push(CmdType type, const std::string& arg) {
  Guard g;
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

void selectRoom(const std::string& uuid) {
  std::string name;
  {
    Guard g;
    for (const sonos::Room& r : state.rooms)
      if (r.uuid == uuid) name = r.name;
    state.roomUuid = uuid;
    state.roomName = name;
    state.trackValid = false;
  }
  prefs.putString("room", uuid.c_str());
  prefs.putString("roomName", name.c_str());
}

static std::string describe(const sharelink::Item& it) {
  return std::string(sharelink::serviceName(it.service)) + " " + it.kind;
}

bool armWrite(const std::string& link, std::string& what) {
  sharelink::Item it;
  if (!sharelink::parse(link, it)) return false;
  what = describe(it);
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

static void playLink(const std::string& link) {
  sharelink::Item it;
  if (!sharelink::parse(link, it)) { app::message(false, "Card", "Link not recognised.", link.substr(0, 30)); return; }
  sonos::Room room;
  if (!currentRoom(room)) { app::message(false, "Card", "Choose a room first."); return; }
  { Guard g; state.loadingUntil = millis() + 8000; }
  char key[8];
  snprintf(key, sizeof(key), "sn%d", (int)it.service);
  int preferred = app::prefs.getInt(key, 0), before = preferred;
  sonos::PlayResult r = sonos::play(room, it, preferred);
  LOG("[sonos] play %s %s in %s -> %d (account %d)\n", sharelink::serviceName(it.service), it.id.c_str(), room.name.c_str(), (int)r, preferred);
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

static size_t httpRead(void* ctx, uint8_t* buf, size_t n) {
  Http* h = (Http*)ctx;
  return buf ? h->read(buf, n) : h->skip(n);
}

static bool artPush(void* ctx, int x, int y, int w, int h, const uint16_t* px) {
  return board::pushArt(*(int*)ctx, x, y, w, h, px);
}

static void netTask(void*) {
  uint32_t lastRooms = 0, lastPoll = 0;
  int failures = 0, drawnEpoch = -1, artTries = 0, triedEpoch = -1;
  uint32_t artNext = 0;                     // when to ask for the cover again
  bool forceRooms = true, roomsOk = false;
  std::string drawnKey, artTried;
  for (;;) {
    if (updater::active()) { delay(250); continue; }        // leave the memory and the radio to the update
    bool up;
    { Guard g; up = state.wifiUp; }
    if (!up) { delay(250); forceRooms = true; continue; }

    if (forceRooms || millis() - lastRooms > (roomsOk ? 60000u : 5000u)) {     // soon again after a miss
      roomsOk = refreshRooms();
      lastRooms = millis();
      forceRooms = false;
    }

    std::vector<app::Cmd> cmds;
    { Guard g; cmds.swap(state.commands); }
    sonos::Room room;
    bool hasRoom = currentRoom(room);
    for (const app::Cmd& c : cmds) {
      if (c.type == app::CMD_REFRESH_ROOMS) forceRooms = true;
      else if (c.type == app::CMD_PLAY_LINK) playLink(c.arg);
      else if (c.type == app::CMD_TRANSPORT && hasRoom) sonos::command(room.coordinatorIp, c.arg.c_str());
    }
    if (!cmds.empty()) delay(250);          // let the speaker settle before asking what it is doing

    // Every second while music plays, so the time on the screen moves. Less often when nothing
    // plays, and while a phone is linked over Bluetooth, which needs the radio too.
    bool busy;
    { Guard g; busy = state.transport == 1 || state.transport == 3 || state.loadingUntil; }
    uint32_t pollEvery = ble::connected() ? 3000 : busy ? 1000 : 2000;
    if (hasRoom && (millis() - lastPoll >= pollEvery || !cmds.empty())) {
      lastPoll = millis();
      sonos::Track track;
      int t = sonos::status(room.coordinatorIp, track);
      if (t >= 0) {
        failures = 0;
        Guard g;
        state.transport = t;
        state.track = track;
        state.trackValid = !track.title.empty();
        if (t == 1) {
          state.loadingUntil = 0;
          if (state.messageTag == "Card" && state.messageOk) state.messageUntil = 0;   // "Starting." has done its job
        }
      } else if (++failures >= 3) {
        failures = 0;
        forceRooms = true;                // the speaker may have a new address or a new group
        Guard g;
        state.trackValid = false;
      }
    }

    // album cover
    if (hasRoom && app::uiScreen.load() == ui::PLAYING) {
      std::string path, key;
      { Guard g; path = state.track.artPath; key = state.track.album.empty() ? path : state.track.album + "|" + state.track.artist; }
      int epoch = ui::artEpoch();
      if (path != artTried || epoch != triedEpoch) { artTried = path; triedEpoch = epoch; artTries = 0; }
      if (!path.empty() && (epoch != drawnEpoch || key != drawnKey) && (artTries == 0 || (int32_t)(millis() - artNext) >= 0)) {
        uint32_t began = millis();
        Http h;
        int status = h.request(room.coordinatorIp, 1400, "GET", path, "", "", 5000), rc = -9;
        if (status == 200) rc = art::drawJpeg(httpRead, &h, artPush, &epoch, ui::ART_X, ui::ART_Y, ui::ART_SIZE);
        LOG("[art] http %d, decode %d, %u ms, try %d\n", status, rc, (unsigned)(millis() - began), artTries + 1);
        // The first time, the speaker has to get the cover from the music service itself, and can
        // be too slow or say it has none. Ask again: soon at first, then less often. Not for a
        // kind of JPEG that cannot be drawn (7, 8); then the album name stays.
        bool drawn = status == 200 && rc == 0, hopeless = status == 200 && (rc == 7 || rc == 8);
        if (drawn || hopeless || ++artTries >= 10) {
          drawnEpoch = epoch;
          drawnKey = key;
          artTries = 0;
        } else {
          artNext = millis() + (artTries < 6 ? 250u << artTries : 15000u);
        }
      }
    }
    delay(40);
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

// Returns false when the card should be read again on the next pass.
static bool onCard(const uint8_t* uid, uint8_t n) {
  bool armed;
  std::string link, what;
  {
    Guard g;
    state.cardPresent = true;
    state.cardUid = hex(uid, n);
    armed = state.writeArmed;
    link = state.writeLink;
    what = state.writeWhat;
  }
  if (armed) {
    int used = 0, capacity = 0;
    nfc::Result r = nfc::writeLink(link, used, capacity);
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
  nfc::Result r = nfc::readLink(link);
  LOG("[nfc] card %s read %d %s\n", hex(uid, n).c_str(), (int)r, link.c_str());
  if (r == nfc::FAILED) return false;                 // card still moving: try again
  if (r == nfc::OK) {
    sharelink::Item it;
    { Guard g; state.cardLink = link; }
    if (sharelink::parse(link, it)) {
      app::message(true, "Card", "Starting.", app::describe(it), "", 6000);
      app::push(app::CMD_PLAY_LINK, link);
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

static void nfcTask(void*) {
  bool ok = nfc::begin();
  LOG("[nfc] PN532 %s\n", ok ? "found" : "not answering on I2C 0x24");
  { Guard g; state.nfcOk = ok; }
  uint8_t last[10], lastLen = 0;
  bool held = false;
  int misses = 0;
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
    if (nfc::present(uid, n)) {
      misses = 0;
      bool same = held && n == lastLen && memcmp(uid, last, n) == 0;
      if (!same) {
        if (onCard(uid, n)) { held = true; lastLen = n; memcpy(last, uid, n); }
      }
    } else if (held && ++misses >= 3) {        // lifted off the pad
      held = false;
      lastLen = 0;
      Guard g;
      state.cardPresent = false;
      state.cardUid.clear();
      state.cardLink.clear();
    }
    delay(150);
  }
}

// ---------------------------------------------------------------- screen task (loop)

static bool roomsOpen = false;

static void buildModel(ui::Model& m) {
  uint32_t now = millis();
  Guard g;
  const app::State& s = state;
  bool msg = s.messageUntil && (int32_t)(s.messageUntil - now) > 0;
  bool loading = s.loadingUntil && (int32_t)(s.loadingUntil - now) > 0;
  m.updatePercent = updater::percent();
  m.pairCode = ble::pairingCode();
  if (m.updatePercent >= 0) m.screen = ui::UPDATE;
  else if (!m.pairCode.empty()) m.screen = ui::PAIR;
  else if (s.apMode) m.screen = ui::SETUP;
  else if (!s.wifiUp) m.screen = ui::BOOT;
  else if (msg) m.screen = ui::MESSAGE;
  else if (s.writeArmed) m.screen = ui::WRITE;
  else if (roomsOpen) m.screen = ui::ROOMS;
  else if (s.trackValid && (s.transport != 0 || loading)) m.screen = ui::PLAYING;
  else m.screen = ui::IDLE;

  if (!s.wifiUp) { m.status = ui::ST_MUTED; m.statusText = "Connecting"; }
  else if (!s.sonosSeen) { m.status = ui::ST_MUTED; m.statusText = "Searching"; }
  else if (s.roomUuid.empty()) { m.status = ui::ST_ALERT; m.statusText = "No room"; }
  else if (!s.nfcOk) { m.status = ui::ST_ALERT; m.statusText = "No reader"; }
  else { m.status = ui::ST_OK; m.statusText = "Ready"; }

  m.room = s.roomName;
  m.address = std::string(HOSTNAME ".local  ") + s.ip;
  m.apName = AP_NAME;
  m.apPage = "http://192.168.4.1";
  m.title = s.track.title;
  m.artist = s.track.artist;
  m.album = s.track.album;
  m.position = s.track.position;
  m.duration = s.track.duration;
  m.transport = loading ? ui::LOADING : s.transport == 1 ? ui::RUNNING : s.transport == 2 ? ui::PAUSED : s.transport == 3 ? ui::LOADING : ui::STOPPED;
  m.rooms.clear();
  m.roomSelected = -1;
  for (size_t i = 0; i < s.rooms.size(); i++) {
    m.rooms.push_back(s.rooms[i].name);
    if (s.rooms[i].uuid == s.roomUuid) m.roomSelected = (int)i;
  }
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

static void handle(const ui::Event& e) {
  switch (e.action) {
    case ui::A_TOGGLE: {
      bool playing;
      { Guard g; playing = state.transport == 1; state.transport = playing ? 2 : 1; }   // shown at once, the next poll confirms
      app::push(app::CMD_TRANSPORT, playing ? "Pause" : "Play");
      break;
    }
    case ui::A_NEXT: app::push(app::CMD_TRANSPORT, "Next"); break;
    case ui::A_PREV: app::push(app::CMD_TRANSPORT, "Previous"); break;
    case ui::A_OPEN_ROOMS: roomsOpen = true; app::push(app::CMD_REFRESH_ROOMS); break;
    case ui::A_BACK: roomsOpen = false; break;
    case ui::A_CANCEL: app::cancelWrite(); break;
    case ui::A_PICK_ROOM: {
      std::string uuid;
      { Guard g; if (e.index >= 0 && e.index < (int)state.rooms.size()) uuid = state.rooms[e.index].uuid; }
      if (!uuid.empty()) app::selectRoom(uuid);
      roomsOpen = false;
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

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(0);           // USB serial: do not wait when no computer is listening
#endif
  LOG("\n" DEVICE_NAME " " FW_VERSION "\n");
  app::stateLock = xSemaphoreCreateMutex();
  board::begin();
  app::prefs.begin("tapdeck", false);
  state.roomUuid = app::prefs.getString("room", "").c_str();
  state.roomName = app::prefs.getString("roomName", "").c_str();
  state.ssid = app::prefs.getString("ssid", "").c_str();
  savedSpeakers = app::prefs.getString("speakers", "").c_str();
  std::string pass = app::prefs.getString("pass", "").c_str();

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
  if (state.ssid.empty()) {
    startAccessPoint();
  } else {
    WiFi.begin(state.ssid.c_str(), pass.c_str());
  }
  app::webBegin();
  ble::begin();
  xTaskCreatePinnedToCore(netTask, "net", 9 * 1024, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(nfcTask, "nfc", 4608, nullptr, 1, nullptr, 1);
}

void loop() {
  static uint32_t bootAt = millis();
  static bool mdnsOn = false;
  uint32_t now = millis();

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
  else if (known && !updater::active() && now - lastJoin > 15000) { lastJoin = now; WiFi.reconnect(); }
  if (connected && !mdnsOn) {
    mdnsOn = MDNS.begin(HOSTNAME);
    if (mdnsOn) MDNS.addService("http", "tcp", 80);
  }

  // A line every 15 s for whoever reads the serial log: memory and how well the radio is heard.
  static uint32_t lastHealth = 0;
  if (now - lastHealth >= 15000) {
    lastHealth = now;
    LOG("[health] memory %u free, %u at worst, %u in one piece; wifi %d dBm on channel %d; bluetooth %s\n",
        (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getMinFreeHeap(), (unsigned)ESP.getMaxAllocHeap(),
        connected ? (int)WiFi.RSSI() : 0, (int)WiFi.channel(), ble::connected() ? "linked" : "waiting");
  }

  // one missed reading does not count as lifting the finger
  static int lastX = 0, lastY = 0, misses = 3;
  int x = 0, y = 0;
  bool down = board::touch(x, y);
  if (down) { lastX = x; lastY = y; misses = 0; }
  else if (misses < 3 && ++misses < 3) { down = true; x = lastX; y = lastY; }
  ui::Model m;
  buildModel(m);
  if (down && m.screen == ui::MESSAGE) { Guard g; state.messageUntil = 0; }   // a tap dismisses a message
  handle(ui::touch(m, down, x, y));

  app::uiScreen.store(m.screen);
  ui::render(m, now);
  app::webLoop();
  delay(8);
}
