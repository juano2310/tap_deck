#include "games.h"

#include <Arduino.h>

#include "app.h"
#include "art.h"
#include "board.h"
#include "ui.h"
#include "updater.h"
#include "zaparoo.h"

#define LOG(...) Serial.printf(__VA_ARGS__)

using app::Guard;
using app::state;

namespace games {

namespace {

const uint32_t GONE = 10000;            // so long without an answer from the MiSTer, and its game leaves the screen
const uint32_t SILENT = 8000;           // so long without a word after a card, and it is given up

TaskHandle_t handle;

// What Zaparoo said about the game that runs. Only the game task uses this.
bool known = false;                     // it said what runs since the connection was made
std::string script, mediaId;            // the text a card for it has, and the number its cover is asked by

// The cover.
int drawnEpoch = -1;                    // the screen that needs no cover any more: drawn, or there is none
int askedEpoch = -1;
uint32_t askedAt = 0;
int tries = 0;
std::string askedId;

void newGame() {
  script.clear();
  mediaId.clear();
  drawnEpoch = askedEpoch = -1;
  tries = 0;
}

// Takes "Starting." off the screen. The caller holds the lock.
void startingDone() {
  if (state.messageTag == "Game" && state.messageOk) state.messageUntil = 0;
}

// `started`: just now, and not only found running.
void runs(const std::string& title, const std::string& system, bool started) {
  Guard g;
  if (started || !state.gameOn) state.gameFront = true;
  state.gameOn = true;
  state.gameTitle = title;
  state.gameSystem = system;
  startingDone();
}

void ended() {
  newGame();
  Guard g;
  state.gameOn = false;
  state.stopSureUntil = 0;
}

void refused(const zapmsg::Message& m) {
  const std::string& c = m.category;
  LOG("[games] not started: %s, %s\n", c.c_str(), m.error.c_str());
  const char* head = "The game did not start.";
  std::string line = m.error.substr(0, 80);
  if (c == "media_not_found") { head = "Game not found."; line = "Is it on the MiSTer? A new game needs a media update in Zaparoo."; }
  else if (c == "busy") { head = "The MiSTer is busy."; line = "Try again in a moment."; }
  else if (c == "blocked") { head = "Not allowed."; line = "A rule in Zaparoo blocks this game."; }
  else if (c == "playtime_limit") { head = "Time is up."; line = "The playtime limit in Zaparoo is reached."; }
  else if (c == "invalid_script") { head = "Card not understood."; line = "Zaparoo cannot read this text."; }
  else if (c == "timeout" || c == "cancelled") return;          // it only stopped waiting: the game may still come
  app::message(false, "Game", head, line, "", 6000);
}

bool artPush(void* epoch, int x, int y, int w, int h, const uint16_t* px) {
  return board::pushArt(*(int*)epoch, x, y, w, h, px);
}

void drawCover() {
  int epoch = app::artOn(ui::GAME);
  if (epoch >= 0 && askedId == mediaId) {
    uint32_t began = millis();
    int rc = art::drawJpeg(zaparoo::readPicture, nullptr, artPush, &epoch, ui::ART_X, ui::ART_Y, ui::ART_SIZE, true);
    LOG("[games] cover: decode %d, %d ms\n", rc, (int)(millis() - began));
    // Not drawn: cut off, no memory now, or another screen came up. Any other reason stays.
    if (rc == 0 || rc > 2 || ++tries >= 3) drawnEpoch = epoch;
  }
  zaparoo::finishPicture();
}

void onMessage(const zapmsg::Message& m, bool& answered) {
  bool front = m.slot.empty() || m.slot == "primary";           // the other slot is for music in the menu
  if (m.method == "media.started" && front) {
    LOG("[games] started: %s, %s\n", m.title.c_str(), m.system.c_str());
    newGame();
    runs(m.title, m.system, true);
    zaparoo::askActive();                                       // for its number: the cover goes by that
  } else if (m.method == "media.stopped" && front && m.reason != "replaced") {
    LOG("[games] ended\n");
    ended();
  } else if (m.id == "active" && !m.failed) {
    known = true;
    if (m.title.empty()) { ended(); return; }
    if (m.mediaId != mediaId) newGame();
    script = m.script;
    mediaId = m.mediaId;
    runs(m.title, m.system, false);
  } else if (m.id == "active") {
    known = true;                                               // it will not say: go on without
  } else if (m.id == "run") {
    answered = true;
    if (m.failed) refused(m);
    else { Guard g; startingDone(); }
  } else if (m.id == "stop" && m.failed) {
    LOG("[games] not stopped: %s\n", m.error.c_str());
    app::message(false, "Game", "It did not stop.", m.error.substr(0, 80));
  } else if (m.id == "cover") {                                 // an answer without a picture
    LOG("[games] no cover: %s\n", m.error.c_str());
    mediaId.clear();                                            // the next look at what runs brings it back: see activeAt
  }
}

void task(void*) {
  std::string host;
  uint16_t port = 0;
  { Guard g; zapmsg::address(state.mister, host, port); }
  std::string card;                     // to be started
  std::string sent;                     // on its way: nothing was heard since
  uint32_t sentAt = 0, triedAt = 0, upAt = 0, activeAt = 0, lastUp = 0, wait = 0;
  bool resent = false;
  for (;;) {
    if (updater::active()) { zaparoo::close(); delay(250); continue; }      // leave the memory and the radio to the update
    bool wifi, stop;
    {
      Guard g;
      wifi = state.wifiUp;
      if (!state.gameWanted.empty()) { card.swap(state.gameWanted); state.gameWanted.clear(); resent = false; }
      stop = state.gameStop;
      state.gameStop = false;
    }
    if (!wifi) zaparoo::close();

    bool up = zaparoo::connected();
    if (!up) {
      // A MiSTer that was switched off and on again only says so when it is spoken to: a card sent
      // to it then is sent once more.
      if (!sent.empty()) { if (card.empty() && !resent) { card = sent; resent = true; } sent.clear(); }
      known = false;
      bool wanted = !card.empty() || stop;
      int status = -1;
      if (wifi && (wanted || millis() - triedAt >= wait)) {
        status = zaparoo::connect(host, port);
        up = status == 101;
        triedAt = millis();
        if (up || wait < 60000) LOG("[games] MiSTer %s (%d)\n", up ? "connected" : "not reachable", status);
        wait = up ? 1000 : wait < 2000 ? 2000 : wait * 2 > 60000 ? 60000 : wait * 2;      // it is often switched off
        if (up) { upAt = activeAt = triedAt; zaparoo::askActive(); }
        else if (!wanted) {                                     // a card tapped meanwhile has its answer: no second wait
          Guard g;
          wanted = !state.gameWanted.empty() || state.gameStop;
          state.gameWanted.clear();
          state.gameStop = false;
        }
      }
      if (!up && wanted) {
        if (status > 0) app::message(false, "Game", "The MiSTer said no.", "Zaparoo answered with error " + std::to_string(status) + ".", "", 6000);
        else app::message(false, "Game", "MiSTer not reachable.", "Is it on, with Zaparoo running?", "", 6000);
        card.clear();
      }
    }
    uint32_t now = millis();
    if (up && known) lastUp = now;                              // a connection that says nothing does not count
    bool lost = now - lastUp > GONE;
    if (lost) newGame();
    {
      Guard g;
      state.misterSeen = lastUp && !lost;
      if (lost) state.gameOn = false;
    }

    if (up) {
      if (stop) zaparoo::stop();
      if (!card.empty() && (known || now - upAt > 3000)) {
        if (card == script) {                                   // it runs already: do not start it over
          std::string title, system;
          { Guard g; title = state.gameTitle; system = state.gameSystem; }
          runs(title, system, true);
        } else {
          LOG("[games] start %s\n", card.c_str());
          sentAt = millis();
          sent = card;
          zaparoo::run(card);                                   // when the connection fails here: see above
        }
        card.clear();
      }
      if (now - activeAt > 60000) { activeAt = now; zaparoo::askActive(); }     // in case something was missed

      zapmsg::Message m;
      bool picture, answered = false;
      for (int i = 0; i < 20 && zaparoo::next(m, picture); i++) {        // while it looks for covers it hardly stops talking
        if (picture) drawCover();
        else onMessage(m, answered);
      }
      if (!sent.empty()) {
        if (answered || (int32_t)(zaparoo::heard() - sentAt) > 0) sent.clear();
        else if (millis() - sentAt > SILENT) {
          sent.clear();
          zaparoo::close();
          app::message(false, "Game", "The MiSTer does not answer.", "Is it still on?", "", 6000);
        }
      }

      int epoch = app::artOn(ui::GAME);
      if (epoch >= 0 && epoch != drawnEpoch && !mediaId.empty() && (epoch != askedEpoch || millis() - askedAt > 15000)) {
        askedEpoch = epoch;
        askedAt = millis();
        askedId = mediaId;
        zaparoo::askCover(mediaId, ui::ART_SIZE > 256 ? 512 : 256);     // one of the sizes Zaparoo makes
      }
    }
    delay(20);
  }
}

}  // namespace

void begin() { xTaskCreatePinnedToCore(task, "games", 5 * 1024, nullptr, 1, &handle, 0); }

unsigned stackLeft() { return handle ? (unsigned)uxTaskGetStackHighWaterMark(handle) : 0; }

}  // namespace games
