#include "ui.h"

#include <atomic>

#include "gfx.h"

using namespace gfx;

namespace ui {

namespace {

const int M = 12;            // page margin
const int BAR_H = 44;        // top bar
const int KEYS_Y = 272;      // soft keys along the foot
const int KEYS_H = 48;
const int ROW_H = 56;
const int ROWS_PER_PAGE = 4;
const int TIGHT_ROW_H = 45;  // of a menu with five, or with four and something under them
const int LOW_ROW_H = 37;    // of a menu with six
const int EDGE = 4;          // the white edge of the row the knob is on
const int LABEL_H = 28;      // section label with its rule
const int BODY_H = 23;       // one line of body text
const int SMALL_H = 18;      // one line of small print
const int HEAD_H = 44;       // one line of a headline
const int IDLE_ROW_Y = 208;  // the room row on the Idle screen

std::atomic<int> g_artEpoch{0};     // -1 while the cover area is being wiped
int artEpochs = 0;                   // the last one given out

struct Drawn {
  bool valid = false;
  Screen screen = BOOT;
  std::string a, b, c, d;   // text shown in the screen's changing regions
  int n1 = -1, n2 = -1, n3 = -1, icon = 0;
  int pressed = -1;
};
Drawn drawn;
int pressed = -1;      // soft key or row under the finger
int downTarget = -1;
int roomPage = 0;
int cursor = -1;       // where the knob is in a list, see entries(); -1 while it is not used
bool byKnob = false;   // the knob was used last, not the screen

// ---- pieces ----------------------------------------------------------------

Color statusColor(Status s) {
  switch (s) {
    case ST_OK: return OK;
    case ST_ALERT: return ALERT;
    case ST_MUTED: return MUTED;
    default: return FAINT;
  }
}

// Top bar: the mark and the name left, status tag or text action right.
void topBar(Status st, const char* tag, bool action = false) {
  Strip s(0, 0, W, BAR_H + 1, BG);
  s.text(fontWordmark, M, 28, "\xEE\x80\x80" "TAP DECK", TEXT, 0, 1);   // U+E000 is the mark, see tools/mkfonts.py
  std::string t = upper(tag);
  int tw = textWidth(fontLabel, t.c_str());
  if (action) {
    s.text(fontLabel, W - M - tw, 27, t.c_str(), TEXT);
  } else {
    s.text(fontLabel, W - M - tw, 27, t.c_str(), TEXT);
    s.dot(W - M - tw - 10, 22, 8, statusColor(st));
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
    Strip s(0, y, W, HEAD_H, BG);
    s.text(fontDisplay, M - 1, y + 34, l.c_str(), TEXT, 0, -1);
    s.push();
    y += HEAD_H;
  }
  return y;
}

int body(int y, const std::string& text, Color c = MUTED) {
  std::vector<std::string> lines = wrap(fontBody, text, W - 2 * M);
  for (const std::string& l : lines) {
    Strip s(0, y, W, BODY_H, BG);
    s.text(fontBody, M, y + 17, l.c_str(), c, W - 2 * M);
    s.push();
    y += BODY_H;
  }
  return y;
}

// Section label: uppercase legend sitting above a full-width rule. LABEL_H tall.
void sectionLabel(int y, const char* label) {
  Strip s(0, y, W, LABEL_H, BG);
  s.text(fontLabel, M, y + 18, upper(label).c_str(), MUTED, 0, 1);
  s.rule(y + LABEL_H - 1);
  s.push();
}

void dataLine(int y, const std::string& text, Color c = TEXT) {
  Strip s(0, y, W, 28, BG);
  s.text(fontMono, M, y + 20, text.c_str(), c, W - 2 * M);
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
      s.text(fontArrow, x + (80 - tw) / 2, KEYS_Y + 35, labels[i], TEXT);
    } else {
      std::string t = upper(labels[i]);
      int tw = textWidth(fontLabel, t.c_str(), 1) - 1;
      s.text(fontLabel, x + (80 - tw) / 2, KEYS_Y + 29, t.c_str(), i == 1 ? midColor : TEXT, 0, 1);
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
    clear(BAR_H + 1, 72);
    int y = headline(72, "Starting.");
    clear(y, y + 8);
    y = body(y + 8, m.gamesOnly ? "Looking for the network." : "Looking for the network and the speakers.");
    clear(y, H);
  }
  drawn.a = m.statusText;
}

void drawSetup(const Model& m, bool full) {
  if (!full && drawn.a == m.apName && drawn.b == m.apPage) return;
  if (m.setupLeaves) topBar(ST_OFF, "Cancel", true);
  else topBar(ST_MUTED, "Setup");
  clear(BAR_H + 1, 54);
  int y = headline(54, "Join Wi-Fi.");
  clear(y, y + 4);
  y = body(y + 4, "Join this network on your phone, then open the page.");
  clear(y, 186);
  sectionLabel(186, "Network");
  clear(214, 218);
  dataLine(218, m.apName);
  clear(246, 250);
  sectionLabel(250, "Page");
  clear(278, 282);
  dataLine(282, m.apPage);
  clear(310, H);
  drawn.a = m.apName; drawn.b = m.apPage;
}

void drawIdle(const Model& m, bool full) {
  bool barChanged = full || drawn.a != m.statusText || drawn.n1 != (int)m.status;
  if (barChanged) topBar(m.status, m.statusText.c_str());
  if (full) {
    clear(BAR_H + 1, 54);
    int y = headline(54, "Place a card.");
    clear(y, y + 8);
    y = body(y + 8, m.gamesOnly ? "It starts on the MiSTer." : "Leave it on the ledge.");     // room for one line
    clear(y, IDLE_ROW_Y - LABEL_H);
    sectionLabel(IDLE_ROW_Y - LABEL_H, m.gamesOnly ? "MiSTer" : "Room");
  }
  if (full || drawn.b != m.room || drawn.pressed != pressed) {
    Strip s(0, IDLE_ROW_Y, W, ROW_H, pressed == 0 ? SURFACE : BG);
    const char* name = m.room.empty() ? "Choose a room" : m.room.c_str();
    s.text(fontRow, M, IDLE_ROW_Y + 36, name, m.room.empty() ? MUTED : TEXT, W - 2 * M - 30);
    if (!m.gamesOnly) s.text(fontArrow, W - M - textWidth(fontArrow, "\u2192"), IDLE_ROW_Y + 39, "\u2192", MUTED);
    s.rule(IDLE_ROW_Y + ROW_H - 1);
    s.push();
  }
  if (full || drawn.c != m.address) {
    // name and IP address on one line: only needed to reach the device from the app
    Strip s(0, IDLE_ROW_Y + ROW_H, W, H - IDLE_ROW_Y - ROW_H, BG);
    s.text(fontSmall, M, 296, m.address.c_str(), MUTED, W - 2 * M);
    s.push();
  }
  drawn.a = m.statusText; drawn.n1 = (int)m.status; drawn.b = m.room; drawn.c = m.address;
}

// The Playing and the Game screen.
void drawPlaying(const Model& m, bool full) {
  const bool game = m.screen == GAME;
  if (game && drawn.a != m.title) full = true;       // another game: the old one's cover goes at once
  if (drawn.icon != m.icon || drawn.d != m.source) full = true;     // the same when a line-in begins or ends
  if (full) {
    // The cover area is wiped here; the network task or the game task repaints it. They run beside
    // this one: told of it any earlier, they would draw the first rows of a cover and lose them again.
    g_artEpoch = -1;
    clear(0, 208);
    const char icon[] = {(char)0xEE, (char)0x84, (char)(0x7F + m.icon), 0};      // U+E100 is the first, see tools/mkfonts.py
    const std::string& legend = game ? m.artist : m.icon ? m.source : m.album;
    for (int y = 0; y < ART_SIZE; y += 48) {
      Strip s(ART_X, ART_Y + y, ART_SIZE, 48, SURFACE);
      if (m.icon) s.text(fontIcon, ART_X + (ART_SIZE - fontIcon.px) / 2, ART_Y + ART_SIZE / 2, icon, TEXT);
      if (y == ART_SIZE - 48) s.text(fontBody, ART_X + M, ART_Y + ART_SIZE - 14, legend.c_str(), MUTED, ART_SIZE - 2 * M);
      s.push();
    }
    g_artEpoch = ++artEpochs;
  }
  // While the knob is turned the line and the text under the cover tell the volume.
  const int vol = m.volumeShown ? 1000 + m.volume : -1;
  const bool swapped = drawn.n3 != vol;
  int bar = (m.duration > 0) ? (int)((long)W * m.position / m.duration) : 0;
  if (m.volumeShown) bar = m.volume > 0 ? W * m.volume / 100 : 0;
  if (bar > W) bar = W;
  if (full || drawn.n1 != bar) {
    Strip s(0, 208, W, 3, LINE);
    s.fill(0, 208, bar, 3, TEXT);
    s.push();
  }
  if (m.volumeShown) {
    if (full || swapped) {
      Strip s(0, 211, W, KEYS_Y - 1 - 211, BG);
      s.text(fontLabel, M, 257, "VOLUME", MUTED, 0, 1);
      if (m.volume >= 0) {
        std::string v = std::to_string(m.volume);
        s.text(fontDisplay, W - M - textWidth(fontDisplay, v.c_str(), -1), 257, v.c_str(), TEXT, 0, -1);
      }
      s.push();
    }
  } else if (full || swapped || drawn.a != m.title || drawn.b != m.artist || drawn.c != m.album) {
    Strip s(0, 211, W, KEYS_Y - 1 - 211, BG);
    // three lines: title, artist, album. A long title takes two lines and the album gives way.
    const int maxW = W - 2 * M;
    std::vector<std::string> t = wrap(fontTitle, m.title.empty() ? "Nothing playing" : m.title, maxW);
    s.text(fontTitle, M, 229, t.empty() ? "" : t[0].c_str(), TEXT, maxW);
    if (t.size() > 1) {
      std::string rest = t[1];
      for (size_t i = 2; i < t.size(); i++) rest += " " + t[i];
      s.text(fontTitle, M, 247, rest.c_str(), TEXT, maxW);
      s.text(fontMeta, M, 265, m.artist.c_str(), MUTED, maxW);
    } else {
      s.text(fontMeta, M, 247, m.artist.c_str(), TEXT, maxW);
      s.text(fontMeta, M, 265, m.album.c_str(), MUTED, maxW);
    }
    s.push();
  }
  const int keys = game ? 10 + m.otherRuns * 2 + m.stopSure : m.transport + 4 * !m.skips;
  if (full || drawn.n2 != keys || drawn.pressed != pressed) {
    const char* mid = m.transport == RUNNING ? "Pause" : m.transport == LOADING ? "Loading" : "Play";
    if (game) softKeys(m.otherRuns ? "Music" : "", m.stopSure ? "Sure?" : "Stop", "", pressed, m.stopSure ? ALERT : TEXT);
    else softKeys(m.skips ? "\u2039" : "", mid, m.skips ? "\u203A" : "", pressed, m.transport == LOADING ? MUTED : TEXT);
  }
  drawn.n3 = vol;
  drawn.a = m.title; drawn.b = m.artist; drawn.c = m.album; drawn.d = m.source; drawn.icon = m.icon; drawn.n1 = bar; drawn.n2 = keys;
}

// The knob goes through the rows of a list and the Back key under them, which goes back.
const int FIRST_ROW = 0;
int rowCount(const Model& m) { return (int)(m.screen == ROOMS ? m.rooms.size() : m.menu.size()); }
int entries(const Model& m) { return rowCount(m) + 1; }
int backEntry(const Model& m) { return rowCount(m); }

// Four rows fill the menu. With more, or with small print under four, all are lower. It has six at most:
// while a game and music run at once.
int menuRowH(const Model& m) {
  const int rows = (int)m.menu.size();
  if (rows > ROWS_PER_PAGE + 1) return LOW_ROW_H;
  return rows > ROWS_PER_PAGE || (rows == ROWS_PER_PAGE && !m.menuFoot.empty()) ? TIGHT_ROW_H : ROW_H;
}

// Where it starts: on what is chosen now, or on the first row.
int firstEntry(const Model& m) {
  int row = m.screen == ROOMS && m.roomSelected > 0 ? m.roomSelected : 0;
  if (m.screen == MENU)
    for (size_t i = 0; i < m.menu.size(); i++)
      if (m.menu[i].on) row = (int)i;
  return row < rowCount(m) ? row + FIRST_ROW : backEntry(m);
}

// True when a row looks different from the last time only because of the finger or the knob.
bool relit(int target, int entry) {
  return (drawn.pressed == target) != (pressed == target) || (drawn.n3 == entry) != (cursor == entry);
}

void drawRooms(const Model& m, bool full) {
  int pages = ((int)m.rooms.size() + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE;
  if (pages < 1) pages = 1;
  if (roomPage >= pages) roomPage = pages - 1;
  std::string sig;
  for (const std::string& r : m.rooms) { sig += r; sig += '\n'; }
  const bool changed = full || drawn.a != sig || drawn.n1 != m.roomSelected || drawn.n2 != roomPage;
  if (full) topBar(ST_OFF, "Rooms", true);
  if (changed || drawn.pressed != pressed || drawn.n3 != cursor) {
    for (int i = 0; i < ROWS_PER_PAGE; i++) {
      int idx = roomPage * ROWS_PER_PAGE + i;
      int y = BAR_H + 1 + i * ROW_H;
      bool has = idx < (int)m.rooms.size(), here = has && cursor == idx + FIRST_ROW;
      if (!changed && !relit(10 + i, idx + FIRST_ROW)) continue;
      Strip s(0, y, W, ROW_H, here || (has && pressed == 10 + i) ? SURFACE : BG);
      if (here) s.fill(0, y, EDGE, ROW_H, TEXT);
      if (has) {
        s.text(fontLabel, M, y + 33, two(idx + 1).c_str(), MUTED);
        s.text(fontRow, M + 28, y + 36, m.rooms[idx].c_str(), TEXT, W - 2 * M - 28 - 32);
        if (idx == m.roomSelected) s.dot(W - M - 7, y + 28, 12, OK);
        else s.text(fontArrow, W - M - textWidth(fontArrow, "\u2192"), y + 39, "\u2192", MUTED);
        if (i < ROWS_PER_PAGE - 1) s.rule(y + ROW_H - 1);
      } else if (i == 0) {
        s.text(fontBody, M, y + 34, "No speakers yet.", MUTED);
      }
      s.push();
    }
    if (changed) clear(BAR_H + 1 + ROWS_PER_PAGE * ROW_H, KEYS_Y - 1);
    softKeys(roomPage > 0 ? "\u2039" : "", "Back", roomPage < pages - 1 ? "\u203A" : "", cursor == backEntry(m) ? 1 : pressed);
  }
  drawn.a = sig; drawn.n1 = m.roomSelected; drawn.n2 = roomPage; drawn.n3 = cursor;
}

// The menu and its pages, six rows at most. What is in them is put together in main.cpp.
void drawMenu(const Model& m, bool full) {
  std::string sig;
  for (const Row& r : m.menu) sig += r.text + "\t" + r.value + (r.on ? "*\n" : "\n");
  for (const std::string& l : m.menuFoot) sig += l + "\n";
  const bool changed = full || drawn.b != sig;
  if (full) topBar(ST_OFF, m.menuTitle.c_str(), true);
  const int h = menuRowH(m);
  int y = BAR_H + 1;
  for (int i = 0; i < (int)m.menu.size(); i++, y += h) {
    const Row& r = m.menu[i];
    const bool here = cursor == i + FIRST_ROW;
    if (!changed && !relit(10 + i, i + FIRST_ROW)) continue;
    Strip s(0, y, W, h, here || pressed == 10 + i ? SURFACE : BG);
    if (here) s.fill(0, y, EDGE, h, TEXT);
    if (r.value.empty()) {
      s.text(fontRow, M, y + h / 2 + 8, r.text.c_str(), TEXT, W - 2 * M - 32);
    } else {                          // what it is over how it is set: side by side there is no room
      s.text(fontLabel, M, y + (h == ROW_H ? 20 : h == TIGHT_ROW_H ? 15 : 13), upper(r.text.c_str()).c_str(), MUTED, 0, 1);
      s.text(h == LOW_ROW_H ? fontBody : fontRow, M, y + (h == ROW_H ? 46 : h == TIGHT_ROW_H ? 37 : 31), r.value.c_str(), TEXT, W - 2 * M - 32);
    }
    if (r.on) s.dot(W - M - 7, y + h / 2, 12, OK);
    else if (r.item != I_SHUFFLE) s.text(fontArrow, W - M - textWidth(fontArrow, "\u2192"), y + h / 2 + 11, "\u2192", MUTED);      // that one leads nowhere: it changes here
    if (y + h < KEYS_Y - 8) s.rule(y + h - 1);       // under the last one that fits is the rule of the keys
    s.push();
  }
  if (changed) {
    std::vector<std::string> foot;
    for (const std::string& l : m.menuFoot)
      for (const std::string& t : wrap(fontBody, l, W - 2 * M)) foot.push_back(t);
    const int lines = (int)m.menuFoot.size(), top = KEYS_Y - 6 - BODY_H * (int)foot.size(), low = KEYS_Y - 8 - SMALL_H * lines;
    if (top >= y) {
      clear(y, top);
      y = top;
      for (const std::string& t : foot) y = body(y, t);
    } else if (lines && low >= y) {   // under four rows in small print, with more there is no room for it
      clear(y, low);
      y = low + SMALL_H * lines;
      Strip s(0, low, W, SMALL_H * lines, BG);
      for (int i = 0; i < lines; i++) s.text(fontSmall, M, low + 13 + SMALL_H * i, m.menuFoot[i].c_str(), MUTED, W - 2 * M);
      s.push();
    }
    clear(y, KEYS_Y - 1);
  }
  if (full || drawn.pressed != pressed || drawn.n3 != cursor) softKeys("", "Back", "", cursor == backEntry(m) ? 1 : pressed);
  drawn.a = m.menuTitle; drawn.b = sig; drawn.n3 = cursor;
}

void drawWrite(const Model& m, bool full, uint32_t now) {
  if (full) {
    topBar(ST_MUTED, "Writing");
    clear(BAR_H + 1, 60);
    int y = headline(60, "Hold a card on the pad.");
    clear(y, y + 16);
    drawn.n3 = y + 16;
    y = body(y + 32, m.writeWhat, TEXT);
    clear(drawn.n3 + 3, drawn.n3 + 16);
    clear(y, KEYS_Y - 1);
  }
  // the moving progress line
  int phase = (int)(now % 1600);
  int x = -96 + (int)((long)(W + 96) * phase / 1600);
  if (full || drawn.n1 != x) {
    Strip s(0, drawn.n3, W, 3, LINE);
    s.fill(x, drawn.n3, 96, 3, TEXT);
    s.push();
    drawn.n1 = x;
  }
  if (full || drawn.pressed != pressed) softKeys("", "Cancel", "", pressed);
}

void drawMessage(const Model& m, bool full) {
  std::string sig = m.messageTag + "|" + m.messageHead + "|" + m.messageLine1 + "|" + m.messageLine2;
  if (!full && drawn.a == sig) return;
  topBar(m.messageOk ? ST_OK : ST_ALERT, m.messageTag.c_str());
  clear(BAR_H + 1, 66);
  int y = headline(66, m.messageHead);
  clear(y, y + 12);
  y += 12;
  if (!m.messageLine1.empty()) y = body(y, m.messageLine1, m.messageOk ? TEXT : ALERT);
  if (!m.messageLine2.empty()) y = body(y, m.messageLine2);
  clear(y, H);
  drawn.a = sig;
}

void drawPair(const Model& m, bool full) {
  if (!full && drawn.a == m.pairCode) return;
  topBar(ST_OK, "Bluetooth");
  int y = BAR_H + 1 + ROW_H / 2;
  clear(BAR_H + 1, y);
  y = headline(y, m.pairCode);
  clear(y, y + 12);
  y = body(y + 12, "Type this code on your phone or computer to pair it.");
  clear(y, H);
  drawn.a = m.pairCode;
}

void drawUpdate(const Model& m, bool full) {
  const int top = BAR_H + 1 + ROW_H / 2, bar = top + HEAD_H + ROW_H / 2;
  if (full) {
    topBar(ST_OK, "Update");
    clear(BAR_H + 1, top);
    int y = headline(top, "Updating.");
    clear(y, bar);
    clear(bar + 6, bar + 6 + LABEL_H / 2);
    y = body(bar + 6 + LABEL_H / 2, "Do not unplug it. It restarts by itself.");
    clear(y, H);
  }
  int x = (int)((long)W * m.updatePercent / 100);
  if (full || drawn.n1 != x) {
    Strip s(0, bar, W, 6, LINE);
    s.fill(0, bar, x, 6, TEXT);
    s.push();
  }
  drawn.n1 = x;
}

// ---- touch -----------------------------------------------------------------

// Target under a point: 0..2 soft keys, 0 the room row on Idle, 3 the cover and the text under it,
// 10.. list rows, -1 none.
int targetAt(const Model& m, int x, int y) {
  switch (m.screen) {
    case SETUP:
      return (m.setupLeaves && y <= BAR_H && x > W / 2) ? 1 : -1;
    case MENU: {
      if (y >= KEYS_Y - 4) return x / 80 == 1 ? 1 : -1;
      if (y <= BAR_H) return x > W / 2 ? 1 : -1;
      int row = (y - BAR_H - 1) / menuRowH(m);
      return row < (int)m.menu.size() ? 10 + row : -1;
    }
    case IDLE:
      return (!m.gamesOnly && y >= IDLE_ROW_Y && y < IDLE_ROW_Y + ROW_H) ? 0 : -1;
    case PLAYING: {
      int t = (y >= KEYS_Y - 4) ? x / 80 : 3;
      return (m.skips || t == 1 || t == 3) ? t : -1;
    }
    case GAME: {
      int t = (y >= KEYS_Y - 4) ? x / 80 : 3;
      return (t == 1 || (m.otherRuns && t != 2)) ? t : -1;
    }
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

// What the row of a list does, counted from the top of the whole list.
Event pick(const Model& m, int row) {
  if (row < 0 || row >= rowCount(m)) return Event();
  if (m.screen == ROOMS) return Event{A_PICK_ROOM, row};
  return Event{A_PICK_ITEM, m.menu[row].item};
}

}  // namespace

int artEpoch() { return g_artEpoch.load(); }

void invalidate() { drawn.valid = false; }

void render(const Model& m, uint32_t now) {
  const bool other = drawn.screen != m.screen || (m.screen == MENU && drawn.a != m.menuTitle);
  const bool full = other || !drawn.valid;
  if (other) cursor = byKnob && isList(m) ? firstEntry(m) : -1;
  if (full) {
    if (drawn.valid && (drawn.screen == PLAYING || drawn.screen == GAME)) g_artEpoch = ++artEpochs;   // leaving the cover behind
    if (m.screen != ROOMS) roomPage = 0;
    else if (drawn.screen != ROOMS && m.roomSelected >= 0) roomPage = m.roomSelected / ROWS_PER_PAGE;
    drawn = Drawn();
  }
  switch (m.screen) {
    case BOOT: drawBoot(m, full); break;
    case SETUP: drawSetup(m, full); break;
    case IDLE: drawIdle(m, full); break;
    case PLAYING:
    case GAME: drawPlaying(m, full); break;
    case ROOMS: drawRooms(m, full); break;
    case MENU: drawMenu(m, full); break;
    case WRITE: drawWrite(m, full, now); break;
    case MESSAGE: drawMessage(m, full); break;
    case PAIR: drawPair(m, full); break;
    case UPDATE: drawUpdate(m, full); break;
  }
  drawn.valid = true;
  drawn.screen = m.screen;
  drawn.pressed = pressed;
}

Event touch(const Model& m, bool down, int x, int y) {
  Event e;
  if (down) {
    byKnob = false;
    cursor = -1;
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
    case SETUP: e.action = A_BACK; break;
    case IDLE: e.action = A_OPEN_ROOMS; break;
    case MENU: e = t == 1 ? Event{A_BACK, 0} : pick(m, t - 10); break;
    case PLAYING: e.action = (t == 0) ? A_PREV : (t == 1) ? A_TOGGLE : (t == 2) ? A_NEXT : m.otherRuns ? A_SHOW_GAME : A_OPEN_MENU; break;
    case GAME: e.action = (t == 1) ? A_STOP_GAME : A_SHOW_MUSIC; break;
    case WRITE: e.action = A_CANCEL; break;
    case ROOMS: {
      int pages = ((int)m.rooms.size() + ROWS_PER_PAGE - 1) / ROWS_PER_PAGE;
      if (t >= 10) {
        e = pick(m, roomPage * ROWS_PER_PAGE + (t - 10));
      } else if (t == 1) e.action = A_BACK;
      else if (t == 0 && roomPage > 0) roomPage--;
      else if (t == 2 && roomPage < pages - 1) roomPage++;
      break;
    }
    default: break;
  }
  return e;
}

bool isList(const Model& m) { return m.screen == MENU || m.screen == ROOMS; }

Event knob(const Model& m, int steps, bool press) {
  Event e;
  if (!steps && !press) return e;
  if (!isList(m)) {
    if (!press) return e;
    byKnob = true;
    if (m.screen == IDLE || m.screen == PLAYING || m.screen == GAME || m.screen == MESSAGE) e.action = A_OPEN_MENU;
    else if (m.screen == SETUP && m.setupLeaves) e.action = A_BACK;
    return e;
  }
  byKnob = true;
  if (cursor < 0) { cursor = firstEntry(m); return e; }      // after a touch it first shows where it is
  cursor += steps;
  if (cursor >= entries(m)) cursor = entries(m) - 1;
  if (cursor < 0) cursor = 0;
  const int row = cursor - FIRST_ROW;
  const bool back = cursor == backEntry(m);
  if (m.screen == ROOMS && !back) roomPage = row / ROWS_PER_PAGE;
  if (press) e = back ? Event{A_BACK, 0} : pick(m, row);
  return e;
}

}  // namespace ui
