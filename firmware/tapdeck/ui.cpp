#include "ui.h"

#include <atomic>

#include "gfx.h"

using namespace gfx;

namespace ui {

namespace {

const int M = 12;            // page margin
const int BAR_H = 36;        // top bar
const int KEYS_Y = 280;      // soft keys along the foot
const int KEYS_H = 40;
const int ROW_H = 48;
const int ROWS_PER_PAGE = 5;

std::atomic<int> g_artEpoch{0};

struct Drawn {
  bool valid = false;
  Screen screen = BOOT;
  std::string a, b, c, d;   // text shown in the screen's changing regions
  int n1 = -1, n2 = -1, n3 = -1;
  int pressed = -1;
};
Drawn drawn;
int pressed = -1;      // soft key or row under the finger
int downTarget = -1;
int roomPage = 0;

// ---- pieces ----------------------------------------------------------------

Color statusColor(Status s) {
  switch (s) {
    case ST_OK: return OK;
    case ST_ALERT: return ALERT;
    case ST_MUTED: return MUTED;
    default: return FAINT;
  }
}

// Top bar: wordmark left, status tag or text action right.
void topBar(Status st, const char* tag, bool action = false) {
  Strip s(0, 0, W, BAR_H + 1, BG);
  s.text(fontWordmark, M, 23, "TAP DECK", TEXT, 0, 3);
  std::string t = upper(tag);
  int tw = textWidth(fontLabel, t.c_str(), 1);
  if (action) {
    s.text(fontLabel, W - M - tw, 22, t.c_str(), TEXT, 0, 1);
  } else {
    s.text(fontLabel, W - M - tw, 22, t.c_str(), TEXT, 0, 1);
    s.dot(W - M - tw - 8 - 3, 18, 6, statusColor(st));
  }
  s.rule(BAR_H);
  s.push();
}

// Splits text into lines no wider than maxW.
std::vector<std::string> wrap(const Font& f, const std::string& text, int maxW, int tracking = 0) {
  std::vector<std::string> lines;
  std::string line, word;
  auto flush = [&]() {
    if (word.empty()) return;
    std::string trial = line.empty() ? word : line + " " + word;
    if (!line.empty() && textWidth(f, trial.c_str(), tracking) > maxW) { lines.push_back(line); line = word; }
    else line = trial;
    word.clear();
  };
  for (char ch : text) {
    if (ch == ' ') flush(); else word += ch;
  }
  flush();
  if (!line.empty()) lines.push_back(line);
  return lines;
}

// Headline block starting at y; returns the y below it.
int headline(int y, const std::string& text) {
  std::vector<std::string> lines = wrap(fontDisplay, text, W - 2 * M, -1);
  for (const std::string& l : lines) {
    Strip s(0, y, W, 38, BG);
    s.text(fontDisplay, M - 1, y + 29, l.c_str(), TEXT, 0, -1);
    s.push();
    y += 38;
  }
  return y;
}

int body(int y, const std::string& text, Color c = MUTED) {
  std::vector<std::string> lines = wrap(fontBody, text, W - 2 * M);
  for (const std::string& l : lines) {
    Strip s(0, y, W, 19, BG);
    s.text(fontBody, M, y + 14, l.c_str(), c);
    s.push();
    y += 19;
  }
  return y;
}

// Section label: uppercase legend sitting above a full-width rule. 24 px tall.
void sectionLabel(int y, const char* label) {
  Strip s(0, y, W, 24, BG);
  s.text(fontLabel, M, y + 14, upper(label).c_str(), MUTED, 0, 1);
  s.rule(y + 23);
  s.push();
}

void dataLine(int y, const std::string& text, Color c = TEXT) {
  Strip s(0, y, W, 22, BG);
  s.text(fontMono, M, y + 15, text.c_str(), c, W - 2 * M);
  s.push();
}

void clear(int y0, int y1) {
  if (y1 > y0) fillRect(0, y0, W, y1 - y0, BG);
}

// Three soft keys. Empty label = unused cell. glyph keys use the arrow font.
void softKeys(const char* left, const char* mid, const char* right, int pressedCell, Color midColor = TEXT) {
  Strip s(0, KEYS_Y - 1, W, KEYS_H + 1, BG);
  s.rule(KEYS_Y - 1);
  const char* labels[3] = {left, mid, right};
  for (int i = 0; i < 3; i++) {
    int x = i * 80;
    if (i == pressedCell && labels[i][0]) s.fill(x, KEYS_Y, 80, KEYS_H, SURFACE);
    if (i > 0 && (labels[i][0] || labels[i - 1][0])) s.fill(x, KEYS_Y, 1, KEYS_H, LINE);
    if (!labels[i][0]) continue;
    bool glyph = (uint8_t)labels[i][0] >= 0x80;
    if (glyph) {
      int tw = textWidth(fontArrow, labels[i]);
      s.text(fontArrow, x + (80 - tw) / 2, KEYS_Y + 28, labels[i], MUTED);
    } else {
      std::string t = upper(labels[i]);
      int tw = textWidth(fontLabel, t.c_str(), 2) - 2;
      s.text(fontLabel, x + (80 - tw) / 2, KEYS_Y + 24, t.c_str(), i == 1 ? midColor : TEXT, 0, 2);
    }
  }
  s.push();
}

std::string two(int n) {
  char b[8];
  b[0] = (char)('0' + (n / 10) % 10); b[1] = (char)('0' + n % 10); b[2] = 0;
  return b;
}

// ---- screens ---------------------------------------------------------------

void drawBoot(const Model& m, bool full) {
  if (!full && drawn.a == m.statusText) return;
  topBar(m.status, m.statusText.c_str());
  if (full) {
    clear(BAR_H + 1, 78);
    int y = headline(78, "Starting.");
    clear(y, y + 8);
    y = body(y + 8, "Looking for the network and the speakers.");
    clear(y, H);
  }
  drawn.a = m.statusText;
}

void drawSetup(const Model& m, bool full) {
  if (!full && drawn.a == m.apName && drawn.b == m.apPage) return;
  topBar(ST_MUTED, "Setup");
  clear(BAR_H + 1, 56);
  int y = headline(56, "Join Wi-Fi.");
  clear(y, y + 8);
  y = body(y + 8, "Join this network on your phone, then open the page.");
  clear(y, 204);
  sectionLabel(204, "Network");
  clear(228, 230);
  dataLine(230, m.apName);
  clear(252, 256);
  sectionLabel(256, "Page");
  clear(280, 282);
  dataLine(282, m.apPage);
  clear(304, H);
  drawn.a = m.apName; drawn.b = m.apPage;
}

void drawIdle(const Model& m, bool full) {
  bool barChanged = full || drawn.a != m.statusText || drawn.n1 != (int)m.status;
  if (barChanged) topBar(m.status, m.statusText.c_str());
  if (full) {
    clear(BAR_H + 1, 64);
    int y = headline(64, "Tap a card.");
    clear(y, y + 8);
    y = body(y + 8, "Leave it on the ledge while it plays.");
    clear(y, 204);
    sectionLabel(204, "Room");
  }
  if (full || drawn.b != m.room || drawn.pressed != pressed) {
    Strip s(0, 228, W, ROW_H + 1, pressed == 0 ? SURFACE : BG);
    const char* name = m.room.empty() ? "Choose a room" : m.room.c_str();
    s.text(fontRow, M, 228 + 30, name, m.room.empty() ? MUTED : TEXT, W - 2 * M - 30);
    s.text(fontArrow, W - M - textWidth(fontArrow, "\u2192"), 228 + 33, "\u2192", MUTED);
    s.rule(228 + ROW_H);
    s.push();
  }
  if (full || drawn.c != m.address) {
    Strip s(0, 277, W, 43, BG);
    s.text(fontLabel, M, 304, upper(m.address.c_str()).c_str(), MUTED, W - 2 * M, 1);
    s.push();
  }
  drawn.a = m.statusText; drawn.n1 = (int)m.status; drawn.b = m.room; drawn.c = m.address;
}

void drawPlaying(const Model& m, bool full) {
  if (full) {
    // the cover area is wiped here; the network task repaints it
    g_artEpoch++;
    for (int y = 0; y < ART_SIZE; y += 40) {
      Strip s(ART_X, ART_Y + y, ART_SIZE, 40, SURFACE);
      if (y == 200) s.text(fontTitle, M, ART_Y + 226, m.album.c_str(), MUTED, W - 2 * M);
      s.push();
    }
  }
  int bar = (m.duration > 0) ? (int)((long)W * m.position / m.duration) : 0;
  if (bar > W) bar = W;
  if (full || drawn.n1 != bar) {
    Strip s(0, 240, W, 1, LINE);
    s.fill(0, 240, bar, 1, TEXT);
    s.push();
  }
  if (full || drawn.a != m.title || drawn.b != m.artist) {
    Strip s(0, 241, W, 38, BG);
    s.text(fontTitle, M, 259, m.title.empty() ? "Nothing playing" : m.title.c_str(), TEXT, W - 2 * M);
    s.text(fontBody, M, 274, m.artist.c_str(), MUTED, W - 2 * M);
    s.push();
  }
  if (full || drawn.n2 != (int)m.transport || drawn.pressed != pressed) {
    const char* mid = m.transport == RUNNING ? "Pause" : m.transport == LOADING ? "Loading" : "Play";
    softKeys("\u2039", mid, "\u203A", pressed, m.transport == LOADING ? MUTED : TEXT);
  }
  drawn.a = m.title; drawn.b = m.artist; drawn.n1 = bar; drawn.n2 = (int)m.transport;
}

void drawRooms(const Model& m, bool full) {
  int pages = ((int)m.rooms.size() + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE;
  if (pages < 1) pages = 1;
  if (roomPage >= pages) roomPage = pages - 1;
  std::string sig;
  for (const std::string& r : m.rooms) { sig += r; sig += '\n'; }
  bool listChanged = full || drawn.a != sig || drawn.n1 != m.roomSelected || drawn.n2 != roomPage || drawn.pressed != pressed;
  if (full) topBar(ST_OFF, "Rooms", true);
  if (listChanged) {
    for (int i = 0; i < ROWS_PER_PAGE; i++) {
      int idx = roomPage * ROWS_PER_PAGE + i;
      int y = BAR_H + 1 + i * ROW_H;
      bool has = idx < (int)m.rooms.size();
      Strip s(0, y, W, ROW_H, (has && pressed == 10 + i) ? SURFACE : BG);
      if (has) {
        s.text(fontLabel, M, y + 28, two(idx + 1).c_str(), MUTED, 0, 1);
        s.text(fontRow, M + 30, y + 30, m.rooms[idx].c_str(), TEXT, W - 2 * M - 30 - 26);
        if (idx == m.roomSelected) s.dot(W - M - 5, y + 24, 6, OK);
        else s.text(fontArrow, W - M - textWidth(fontArrow, "\u2192"), y + 33, "\u2192", MUTED);
        if (i < ROWS_PER_PAGE - 1) s.rule(y + ROW_H - 1);
      } else if (i == 0) {
        s.text(fontBody, M, y + 28, "No speakers found yet.", MUTED);
      }
      s.push();
    }
    clear(BAR_H + 1 + ROWS_PER_PAGE * ROW_H, KEYS_Y - 1);
    softKeys(roomPage > 0 ? "\u2039" : "", "Back", roomPage < pages - 1 ? "\u203A" : "", pressed);
  }
  drawn.a = sig; drawn.n1 = m.roomSelected; drawn.n2 = roomPage;
}

void drawWrite(const Model& m, bool full, uint32_t now) {
  if (full) {
    topBar(ST_MUTED, "Writing");
    clear(BAR_H + 1, 64);
    int y = headline(64, "Hold a card on the pad.");
    clear(y, y + 24);
    drawn.n3 = y + 24;
    y = body(y + 40, m.writeWhat, TEXT);
    clear(drawn.n3 + 1, drawn.n3 + 16);
    clear(y, KEYS_Y - 1);
  }
  // the one-pixel progress line
  int phase = (int)(now % 1600);
  int x = -96 + (int)((long)(W + 96) * phase / 1600);
  if (full || drawn.n1 != x) {
    Strip s(0, drawn.n3, W, 1, LINE);
    s.fill(x, drawn.n3, 96, 1, TEXT);
    s.push();
    drawn.n1 = x;
  }
  if (full || drawn.pressed != pressed) softKeys("", "Cancel", "", pressed);
}

void drawMessage(const Model& m, bool full) {
  std::string sig = m.messageTag + "|" + m.messageHead + "|" + m.messageLine1 + "|" + m.messageLine2;
  if (!full && drawn.a == sig) return;
  topBar(m.messageOk ? ST_OK : ST_ALERT, m.messageTag.c_str());
  clear(BAR_H + 1, 78);
  int y = headline(78, m.messageHead);
  clear(y, y + 16);
  y += 16;
  if (!m.messageLine1.empty()) { dataLine(y, m.messageLine1, m.messageOk ? TEXT : ALERT); y += 22; }
  if (!m.messageLine2.empty()) { dataLine(y, m.messageLine2, MUTED); y += 22; }
  clear(y, H);
  drawn.a = sig;
}

// ---- touch -----------------------------------------------------------------

// Target under a point: 0..2 soft keys, 0 the room row on Idle, 10.. list rows, -1 none.
int targetAt(const Model& m, int x, int y) {
  switch (m.screen) {
    case IDLE:
      return (y >= 228 && y < 228 + ROW_H) ? 0 : -1;
    case PLAYING:
      return (y >= KEYS_Y - 4) ? x / 80 : -1;
    case ROOMS:
      if (y >= KEYS_Y - 4) return x / 80;
      if (y > BAR_H && y < BAR_H + 1 + ROWS_PER_PAGE * ROW_H) return 10 + (y - BAR_H - 1) / ROW_H;
      if (y <= BAR_H && x > W / 2) return 1;    // "Rooms" action in the bar also goes back
      return -1;
    case WRITE:
      return (y >= KEYS_Y - 4) ? 1 : -1;
    default:
      return -1;
  }
}

}  // namespace

int artEpoch() { return g_artEpoch.load(); }

void invalidate() { drawn.valid = false; }

void render(const Model& m, uint32_t now) {
  bool full = !drawn.valid || drawn.screen != m.screen;
  if (full) {
    if (drawn.valid && drawn.screen == PLAYING) g_artEpoch++;   // leaving the cover behind
    if (m.screen != ROOMS) roomPage = 0;
    else if (drawn.screen != ROOMS && m.roomSelected >= 0) roomPage = m.roomSelected / ROWS_PER_PAGE;
    drawn = Drawn();
  }
  switch (m.screen) {
    case BOOT: drawBoot(m, full); break;
    case SETUP: drawSetup(m, full); break;
    case IDLE: drawIdle(m, full); break;
    case PLAYING: drawPlaying(m, full); break;
    case ROOMS: drawRooms(m, full); break;
    case WRITE: drawWrite(m, full, now); break;
    case MESSAGE: drawMessage(m, full); break;
  }
  drawn.valid = true;
  drawn.screen = m.screen;
  drawn.pressed = pressed;
}

Event touch(const Model& m, bool down, int x, int y) {
  Event e;
  if (down) {
    int t = targetAt(m, x, y);
    if (downTarget == -1 && pressed == -1) downTarget = t >= 0 ? t : -2;   // first contact decides the target
    pressed = (t == downTarget) ? t : -1;
    return e;
  }
  int t = pressed;
  pressed = -1;
  downTarget = -1;
  if (t < 0) return e;
  switch (m.screen) {
    case IDLE: e.action = A_OPEN_ROOMS; break;
    case PLAYING: e.action = (t == 0) ? A_PREV : (t == 1) ? A_TOGGLE : A_NEXT; break;
    case WRITE: e.action = A_CANCEL; break;
    case ROOMS: {
      int pages = ((int)m.rooms.size() + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE;
      if (t >= 10) {
        int idx = roomPage * ROWS_PER_PAGE + (t - 10);
        if (idx < (int)m.rooms.size()) { e.action = A_PICK_ROOM; e.index = idx; }
      } else if (t == 1) e.action = A_BACK;
      else if (t == 0 && roomPage > 0) roomPage--;
      else if (t == 2 && roomPage < pages - 1) roomPage++;
      break;
    }
    default: break;
  }
  return e;
}

}  // namespace ui
