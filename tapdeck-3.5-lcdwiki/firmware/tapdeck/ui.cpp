#include "ui.h"

#include <atomic>

#include "gfx.h"

using namespace gfx;

namespace ui {

namespace {

// Every screen but the room list has the same two parts, those of a printed card: a square picture
// from edge to edge, and a black panel with the words under it. Without a cover the square holds a
// drawing on a plain ground. A line between the two tells how far something is.
const int M = 20;                    // page margin
const int STAGE = ART_SIZE;          // the square
const int SEAM_H = 3;                // the line under it
const int PANEL_Y = STAGE + SEAM_H;
const int LINE1 = 357;               // baseline of the first line under the square
const int KEYS_Y = 408;              // the keys: three across, their middle on KEYS_CY
const int KEYS_CY = 440;
const int KEY_D = 52;                // the round one in the middle
const int KEY_X[3] = {64, W / 2, W - 64};
const int ROOM_Y = 412;              // the room on the Idle screen, down to the foot
const int BAR_H = 56;                // bar over the room list
const int ROW_H = 56;
const int EDGE = 4;                  // the white edge of the row the knob is on

// Drawings of fontIcon and signs of fontKey: assets/icons/icons.py, in the order they have there.
#define ICON_CARD "\xEE\x86\x80"
#define ICON_WAVE1 "\xEE\x86\x81"
#define ICON_WAVE2 "\xEE\x86\x82"
#define ICON_WAVE3 "\xEE\x86\x83"
#define ICON_CHECK "\xEE\x86\x84"
#define ICON_ALERT "\xEE\x86\x85"
#define ICON_WIFI "\xEE\x86\x86"
#define ICON_PAD "\xEE\x86\x87"
#define ICON_DISC "\xEE\x84\x82"
#define MARK "\xEE\x80\x80"          // the logo's, in both fonts
#define KEY_PREVIOUS "\xEE\x88\x80"
#define KEY_PLAY "\xEE\x88\x81"
#define KEY_PAUSE "\xEE\x88\x82"
#define KEY_NEXT "\xEE\x88\x83"
#define KEY_STOP "\xEE\x88\x84"
#define KEY_MUSIC "\xEE\x88\x85"
#define KEY_CLOSE "\xEE\x88\x86"
#define KEY_CHECK "\xEE\x88\x87"
#define KEY_BACK "\xEE\x88\x88"
#define KEY_ON "\xEE\x88\x89"
#define KEY_SPEAKER "\xEE\x88\x8A"
#define KEY_VOLUME "\xEE\x88\x8B"
#define KEY_PAD "\xEE\x88\x8C"

std::atomic<int> g_artEpoch{0};     // -1 while the cover area is being wiped
int artEpochs = 0;                   // the last one given out

struct Drawn {
  bool valid = false;
  Screen screen = BOOT;
  std::string a, b, c, d;   // text shown in the screen's changing regions
  int n1 = -1, n2 = -1, n3 = -1, icon = 0;
  int phase = -1;           // of what moves
  int pressed = -1;
};
Drawn drawn;
int pressed = -1;      // key or row under the finger
int downTarget = -1;
int roomPage = 0;
int cursor = -1;       // where the knob is in a list, see entries(); -1 while it is not used
bool byKnob = false;   // the knob was used last, not the screen

// ---- pieces ----------------------------------------------------------------

// Draws a part of the screen from y0 to y1, as many strips as it takes. draw(Strip&) draws all of it
// each time; what is outside the strip is left out.
template <class F>
void region(int y0, int y1, Color ground, F draw) {
  const int most = Strip::MAX_PIXELS / W;
  for (int y = y0; y < y1; y += most) {
    Strip s(0, y, W, y1 - y < most ? y1 - y : most, ground);
    draw(s);
    s.push();
  }
}

void clear(int y0, int y1) {
  if (y1 > y0) fillRect(0, y0, W, y1 - y0, BG);
}

// a colour between two others, `at` of `of` steps from the first
Color mix(Color a, Color b, int at, int of) {
  auto part = [&](int shift, int mask) { return (((a >> shift) & mask) * (of - at) + ((b >> shift) & mask) * at) / of << shift; };
  return (Color)(part(11, 31) | part(5, 63) | part(0, 31));
}

// Splits text into lines no wider than maxW. The last of `most` lines takes all that is left.
std::vector<std::string> wrap(const Font& f, const std::string& text, int maxW, size_t most = 9) {
  std::vector<std::string> lines;
  std::string line, word;
  auto flush = [&]() {
    if (word.empty()) return;
    std::string trial = line.empty() ? word : line + " " + word;
    if (!line.empty() && lines.size() + 1 < most && textWidth(f, trial.c_str()) > maxW) { lines.push_back(line); line = word; }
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

// The same with lines about equally long, so that no single word is left over at the end.
std::vector<std::string> balance(const Font& f, const std::string& text, int maxW, size_t most = 9) {
  std::vector<std::string> best = wrap(f, text, maxW, most);
  if (best.size() < 2 || textWidth(f, best.back().c_str()) > maxW) return best;
  for (int w = maxW - 8; w > maxW / 2; w -= 8) {
    std::vector<std::string> t = wrap(f, text, w);
    if (t.size() > best.size()) break;
    best = t;
  }
  return best;
}

void centred(Strip& s, const Font& f, int cx, int baseline, const char* text, Color c) {
  s.text(f, cx - textWidth(f, text) / 2, baseline, text, c);
}

// The mark on the left, and what goes on on the right with a dot in the colour of how it goes.
void header(Strip& s, Status st, const std::string& tag, Color ink = TEXT) {
  s.text(fontKey, M, 34, MARK, ink);
  std::string t = upper(tag.c_str());
  int x = W - M - textWidth(fontLabel, t.c_str());
  s.text(fontLabel, x, 39, t.c_str(), ink);
  if (ink == TEXT) s.dot(x - 13, 34, 8, st == ST_OK ? OK : st == ST_ALERT ? ALERT : MUTED);
}

void legend(Strip& s, const std::string& text) {
  s.text(fontLabel, M, STAGE - M, text.c_str(), MUTED, W - 2 * M);
}

void icon(Strip& s, const char* glyph, Color c) { s.text(fontIcon, (W - fontIcon.px) / 2, STAGE / 2, glyph, c); }

// The line between the square and the panel. Nothing is drawn of it when there is nothing to tell.
void seam(int filled, bool shown = true) {
  Strip s(0, STAGE, W, SEAM_H, shown ? LINE : BG);
  if (shown) s.fill(0, STAGE, filled, SEAM_H, TEXT);
  s.push();
}

// What a screen says: a headline of one or two lines, then sentences. Fills the panel down to `end`.
void says(const std::string& head, const std::vector<std::string>& body, int end) {
  std::vector<std::string> h = balance(fontHead, head, W - 2 * M, 2), b;
  for (const std::string& l : body)
    for (const std::string& t : balance(fontBody, l, W - 2 * M)) b.push_back(t);
  region(PANEL_Y, end, BG, [&](Strip& s) {
    int y = LINE1;
    for (const std::string& t : h) { s.text(fontHead, M, y, t.c_str(), TEXT, W - 2 * M); y += 29; }
    y -= 2;
    for (const std::string& t : b) { s.text(fontBody, M, y, t.c_str(), MUTED, W - 2 * M); y += 22; }
  });
}

enum Look : uint8_t { FILLED, QUIET, WAITS, ASKS };      // of the key in the middle

// The three keys. An empty one is not drawn.
void keys(const char* left, const char* mid, const char* right, Look look = FILLED, int phase = 0) {
  Strip s(0, KEYS_Y, W, H - KEYS_Y, BG);
  const char* sign[3] = {left, mid, right};
  for (int i = 0; i < 3; i += 2) {
    if (!sign[i][0]) continue;
    if (pressed == i) s.dot(KEY_X[i], KEYS_CY, KEY_D, SURFACE);
    centred(s, fontKey, KEY_X[i], KEYS_CY, sign[i], TEXT);
  }
  const int cx = KEY_X[1];
  if (look == ASKS) {                                    // as wide as a third of the screen, which is what it answers to
    const int half = W / 6 - KEY_D / 2;
    const Color c = pressed == 1 ? TEXT : ALERT;
    s.dot(cx - half, KEYS_CY, KEY_D, c);
    s.dot(cx + half, KEYS_CY, KEY_D, c);
    s.fill(cx - half, KEYS_CY - KEY_D / 2, 2 * half, KEY_D, c);
    centred(s, fontBody, cx, KEYS_CY + 6, mid, BG);
  } else if (look == WAITS) {
    s.dot(cx, KEYS_CY, KEY_D, SURFACE);
    for (int i = 0; i < 3; i++) s.dot(cx + (i - 1) * 11, KEYS_CY, 6, i == phase ? TEXT : LINE);
  } else {
    s.dot(cx, KEYS_CY, KEY_D, look == QUIET ? (pressed == 1 ? LINE : SURFACE) : pressed == 1 ? MUTED : TEXT);
    centred(s, fontKey, cx, KEYS_CY, mid, look == QUIET ? TEXT : BG);
  }
  s.push();
}

// ---- screens ---------------------------------------------------------------

void drawBoot(const Model& m, bool full) {
  if (!full && drawn.a == m.statusText) return;
  region(0, full ? STAGE : 64, SURFACE, [&](Strip& s) {
    header(s, m.status, m.statusText);
    icon(s, MARK, TEXT);
  });
  if (full) {
    seam(0, false);
    says("Starting.", {m.gamesOnly ? "Looking for the network." : "Looking for the network and the speakers."}, H);
  }
  drawn.a = m.statusText;
}

void drawSetup(const Model& m, bool full) {
  if (!full && drawn.a == m.apName && drawn.b == m.apPage) return;
  region(0, STAGE, SURFACE, [&](Strip& s) {
    if (m.setupLeaves) {
      s.text(fontKey, M, 34, MARK, TEXT);
      s.text(fontKey, W - M - 20, 34, KEY_CLOSE, TEXT);     // its ink ends at the margin
    } else header(s, ST_MUTED, "Setup");
    icon(s, ICON_WIFI, TEXT);
  });
  seam(0, false);
  region(PANEL_Y, H, BG, [&](Strip& s) {
    s.text(fontHead, M, LINE1 - 2, "Join Wi-Fi.", TEXT);
    int y = 381;
    for (const std::string& l : balance(fontBody, "Join this network on your phone, then open the page.", W - 2 * M)) { s.text(fontBody, M, y, l.c_str(), MUTED); y += 22; }
    s.text(fontLabel, M, 436, "NETWORK", MUTED);
    s.text(fontData, 100, 437, m.apName.c_str(), TEXT, W - M - 100);
    s.text(fontLabel, M, 461, "PAGE", MUTED);
    s.text(fontData, 100, 462, m.apPage.c_str(), TEXT, W - M - 100);
  });
  drawn.a = m.apName; drawn.b = m.apPage;
}

void drawIdle(const Model& m, bool full) {
  auto stage = [&](Strip& s) {
    header(s, m.status, m.statusText);
    for (const char* i : {ICON_CARD, ICON_WAVE1, ICON_WAVE2, ICON_WAVE3}) icon(s, i, TEXT);
    legend(s, m.address);           // only needed to reach the device from the app
  };
  if (full) {
    region(0, STAGE, SURFACE, stage);
    seam(0, false);
    says("Place a card.", {m.gamesOnly ? "The game starts on the MiSTer." : "Leave it on the ledge while it plays."}, ROOM_Y);
  } else {
    if (drawn.a != m.statusText || drawn.n1 != (int)m.status) region(0, 64, SURFACE, stage);
    if (drawn.c != m.address) region(STAGE - 48, STAGE, SURFACE, stage);
  }
  if (full || drawn.b != m.room || drawn.pressed != pressed) {
    Strip s(0, ROOM_Y, W, H - ROOM_Y, pressed == 0 ? SURFACE : BG);
    const int middle = ROOM_Y + (H - ROOM_Y) / 2;
    s.fill(M, ROOM_Y, W - 2 * M, 1, LINE);
    s.text(fontKey, m.gamesOnly ? M - 1 : M - 5, middle, m.gamesOnly ? KEY_PAD : KEY_SPEAKER, MUTED);      // their ink starts at the margin
    s.text(fontTitle, M + 32, middle + 7, m.room.empty() ? "Choose a room" : m.room.c_str(), TEXT, W - 2 * M - 64);
    if (!m.gamesOnly) s.text(fontKey, W - M - 20, middle, KEY_ON, MUTED);
    s.push();
  }
  drawn.a = m.statusText; drawn.n1 = (int)m.status; drawn.b = m.room; drawn.c = m.address;
}

// The Playing and the Game screen.
void drawPlaying(const Model& m, bool full, uint32_t now) {
  const bool game = m.screen == GAME;
  if (game && drawn.a != m.title) full = true;       // another game: the old one's cover goes at once
  if (drawn.icon != m.icon || drawn.d != m.source) full = true;     // the same when a line-in begins or ends
  if (full) {
    // The cover area is wiped here; the network task or the game task repaints it. They run beside
    // this one: told of it any earlier, they would draw the first rows of a cover and lose them again.
    g_artEpoch = -1;
    const char source[] = {(char)0xEE, (char)0x84, (char)(0x7F + m.icon), 0};      // U+E100 is the first, see assets/icons/icons.py
    region(0, STAGE, SURFACE, [&](Strip& s) {
      if (m.icon) icon(s, source, TEXT);
      else icon(s, game ? ICON_PAD : ICON_DISC, LINE);
      if (m.icon) legend(s, upper(m.source.c_str()));
    });
    g_artEpoch = ++artEpochs;
  }
  // While the knob is turned the line and the text under the cover tell the volume.
  const int vol = m.volumeShown ? 1000 + m.volume : -1;
  const bool swapped = drawn.n3 != vol;
  int bar = (m.duration > 0) ? (int)((long)W * m.position / m.duration) : -1;        // -1: it has no end
  if (m.volumeShown) bar = m.volume > 0 ? W * m.volume / 100 : 0;
  if (bar > W) bar = W;
  if (full || drawn.n1 != bar) seam(bar, bar >= 0);
  if (m.volumeShown) {
    if (full || swapped) {
      region(PANEL_Y, KEYS_Y, BG, [&](Strip& s) {
        s.text(fontKey, M - 2, 366, KEY_VOLUME, MUTED);
        if (m.volume < 0) return;
        std::string v = std::to_string(m.volume);
        s.text(fontNumber, W - M - textWidth(fontNumber, v.c_str()), 388, v.c_str(), TEXT);
      });
    }
  } else if (full || swapped || drawn.a != m.title || drawn.b != m.artist || drawn.c != m.album) {
    // The title on one line or two, then artist and album together.
    const int maxW = W - 2 * M;
    std::vector<std::string> t = balance(fontTitle, m.title.empty() ? "Nothing playing" : m.title, maxW, 2);
    std::string by = m.artist;
    if (!by.empty() && !m.album.empty()) by += "  \xC2\xB7  ";
    by += m.album;
    region(PANEL_Y, KEYS_Y, BG, [&](Strip& s) {
      int y = t.size() > 1 ? LINE1 - 6 : LINE1 + 1;
      for (const std::string& l : t) { s.text(fontTitle, M, y, l.c_str(), TEXT, maxW); y += 25; }
      s.text(fontBody, M, y, by.c_str(), MUTED, maxW);
    });
  }
  const int which = game ? 10 + m.otherRuns * 2 + m.stopSure : m.transport + 4 * !m.skips;
  const int phase = !game && m.transport == LOADING ? now / 250 % 3 : -1;
  if (full || drawn.n2 != which || drawn.phase != phase || drawn.pressed != pressed) {
    if (game) keys(m.otherRuns ? KEY_MUSIC : "", m.stopSure ? "End game?" : KEY_STOP, "", m.stopSure ? ASKS : FILLED);
    else keys(m.skips ? KEY_PREVIOUS : "", m.transport == RUNNING ? KEY_PAUSE : KEY_PLAY, m.skips ? KEY_NEXT : "", phase >= 0 ? WAITS : FILLED, phase);
  }
  drawn.n3 = vol; drawn.phase = phase;
  drawn.a = m.title; drawn.b = m.artist; drawn.c = m.album; drawn.d = m.source; drawn.icon = m.icon; drawn.n1 = bar; drawn.n2 = which;
}

// Seven rooms fill the screen. When there are more, six leave room for the keys that turn the page.
int rowsPerPage(const Model& m) { return m.rooms.size() > 7 ? 6 : 7; }
int pageCount(const Model& m) {
  int n = ((int)m.rooms.size() + rowsPerPage(m) - 1) / rowsPerPage(m);
  return n < 1 ? 1 : n;
}

// The knob goes through the rows of a list and the bar over them, which goes back.
const int FIRST_ROW = 1;             // the bar is entry 0
int rowCount(const Model& m) { return (int)(m.screen == ROOMS ? m.rooms.size() : m.menu.size()); }
int entries(const Model& m) { return rowCount(m) + 1; }
int backEntry(const Model&) { return 0; }

// Where it starts: on what is chosen now, or on the first row.
int firstEntry(const Model& m) {
  int row = m.screen == ROOMS && m.roomSelected > 0 ? m.roomSelected : 0;
  if (m.screen == MENU)
    for (size_t i = 0; i < m.menu.size(); i++)
      if (m.menu[i].on) row = (int)i;
  return row < rowCount(m) ? row + FIRST_ROW : backEntry(m);
}

// The bar over a list: what it is, and the way back.
void listBar(const char* title) {
  Strip s(0, 0, W, BAR_H, pressed == 1 || cursor == 0 ? SURFACE : BG);
  if (cursor == 0) s.fill(0, 0, EDGE, BAR_H, TEXT);
  s.text(fontKey, M - 8, BAR_H / 2, KEY_BACK, TEXT);
  s.text(fontTitle, M + 32, BAR_H / 2 + 7, title, TEXT, W - 2 * M - 32);
  s.push();
}

// True when a row looks different from the last time only because of the finger or the knob.
bool relit(int target, int entry) {
  return (drawn.pressed == target) != (pressed == target) || (drawn.n3 == entry) != (cursor == entry);
}

void drawRooms(const Model& m, bool full) {
  const int pages = pageCount(m), rows = rowsPerPage(m);
  if (roomPage >= pages) roomPage = pages - 1;
  std::string sig;
  for (const std::string& r : m.rooms) { sig += r; sig += '\n'; }
  const bool changed = full || drawn.a != sig || drawn.n1 != m.roomSelected || drawn.n2 != roomPage;
  if (full || relit(1, 0)) listBar("Rooms");
  for (int i = 0; i < rows; i++) {
    int idx = roomPage * rows + i;
    int y = BAR_H + i * ROW_H;
    bool has = idx < (int)m.rooms.size(), here = has && cursor == idx + FIRST_ROW;
    if (!changed && !relit(10 + i, idx + FIRST_ROW)) continue;
    Strip s(0, y, W, ROW_H, here || (has && pressed == 10 + i) ? SURFACE : BG);
    if (has) {
      bool on = idx == m.roomSelected;
      s.fill(M, y, W - 2 * M, 1, LINE);
      if (here) s.fill(0, y, EDGE, ROW_H, TEXT);
      s.text(fontTitle, M, y + 35, m.rooms[idx].c_str(), TEXT, W - 2 * M - 40);
      if (on) s.text(fontKey, W - M - 25, y + ROW_H / 2, KEY_CHECK, OK);
    } else if (i == 0) {
      s.text(fontBody, M, y + 34, "No speakers yet.", MUTED);
    }
    s.push();
  }
  if (pages == 1) {
    if (changed) clear(BAR_H + rows * ROW_H, H);
  } else if (changed || drawn.pressed != pressed) {
    clear(BAR_H + rows * ROW_H, KEYS_Y);
    Strip s(0, KEYS_Y, W, H - KEYS_Y, BG);
    for (int i : {0, 2}) {
      bool can = i ? roomPage < pages - 1 : roomPage > 0;
      if (can && pressed == i) s.dot(KEY_X[i], KEYS_CY, KEY_D, SURFACE);
      centred(s, fontKey, KEY_X[i], KEYS_CY, i ? KEY_ON : KEY_BACK, can ? TEXT : LINE);
    }
    for (int i = 0; i < pages && i < 8; i++) s.dot(W / 2 + (2 * i - pages + 1) * 8, KEYS_CY, 8, i == roomPage ? TEXT : LINE);
    s.push();
  }
  drawn.a = sig; drawn.n1 = m.roomSelected; drawn.n2 = roomPage; drawn.n3 = cursor;
}

// The menu and its pages. What is in them is put together in main.cpp.
void drawMenu(const Model& m, bool full) {
  std::string sig;
  for (const Row& r : m.menu) sig += r.text + "\t" + r.value + (r.on ? "*\n" : "\n");
  for (const std::string& l : m.menuFoot) sig += l + "\n";
  const bool changed = full || drawn.b != sig;
  if (full || relit(1, 0)) listBar(m.menuTitle.c_str());
  for (int i = 0; i < (int)m.menu.size(); i++) {
    const Row& r = m.menu[i];
    const bool here = cursor == i + FIRST_ROW;
    if (!changed && !relit(10 + i, i + FIRST_ROW)) continue;
    const int y = BAR_H + i * ROW_H, right = W - M - 32;
    Strip s(0, y, W, ROW_H, here || pressed == 10 + i ? SURFACE : BG);
    s.fill(M, y, W - 2 * M, 1, LINE);
    if (here) s.fill(0, y, EDGE, ROW_H, TEXT);
    s.text(fontTitle, M, y + 35, r.text.c_str(), TEXT, right - M);
    if (!r.value.empty()) {
      const int most = right - M - textWidth(fontTitle, r.text.c_str()) - 16, wide = textWidth(fontBody, r.value.c_str());
      s.text(fontBody, right - (wide < most ? wide : most), y + 34, r.value.c_str(), MUTED, most);
    }
    if (r.on) s.text(fontKey, W - M - 25, y + ROW_H / 2, KEY_CHECK, OK);
    else if (r.item != I_SHUFFLE) s.text(fontKey, W - M - 20, y + ROW_H / 2, KEY_ON, MUTED);      // that one leads nowhere: it changes here
    s.push();
  }
  if (changed) {
    std::vector<std::string> foot;
    for (const std::string& l : m.menuFoot)
      for (const std::string& t : balance(fontBody, l, W - 2 * M)) foot.push_back(t);
    region(BAR_H + (int)m.menu.size() * ROW_H, H, BG, [&](Strip& s) {
      int y = H - M - 22 * ((int)foot.size() - 1);
      for (const std::string& t : foot) { s.text(fontBody, M, y, t.c_str(), MUTED, W - 2 * M); y += 22; }
    });
  }
  drawn.a = m.menuTitle; drawn.b = sig; drawn.n3 = cursor;
}

void drawWrite(const Model& m, bool full, uint32_t now) {
  // The waves go out from the card, one after the other.
  const int steps = 24, phase = now / 60 % steps;
  auto waves = [&](Strip& s) {
    const char* w[3] = {ICON_WAVE1, ICON_WAVE2, ICON_WAVE3};
    for (int i = 0; i < 3; i++) {
      int at = (phase + steps - i * 4) % steps, light = at < 4 ? at : at < 14 ? 14 - at : 0;     // up in 4 steps, down in 10
      icon(s, w[i], mix(LINE, TEXT, at < 4 ? light * 10 : light * 4, 40));
    }
  };
  if (full) {
    region(0, STAGE, SURFACE, [&](Strip& s) {
      header(s, ST_MUTED, "Writing");
      icon(s, ICON_CARD, TEXT);
      waves(s);
    });
    seam(0, false);
    region(PANEL_Y, KEYS_Y, BG, [&](Strip& s) {
      s.text(fontTitle, M, LINE1 + 1, "Hold a card on the pad.", TEXT);
      s.text(fontBody, M, LINE1 + 26, m.writeWhat.c_str(), MUTED, W - 2 * M);
    });
  } else if (drawn.phase != phase) {
    Strip s(W / 2 + 16, STAGE / 2 - 42, 48, 84, SURFACE);
    waves(s);
    s.push();
  }
  if (full || drawn.pressed != pressed) keys("", KEY_CLOSE, "", QUIET);
  drawn.phase = phase;
}

void drawMessage(const Model& m, bool full) {
  std::string sig = (m.messageOk ? "" : "!") + m.messageTag + "|" + m.messageHead + "|" + m.messageLine1 + "|" + m.messageLine2;
  if (!full && drawn.a == sig) return;
  region(0, STAGE, m.messageOk ? OK : ALERT, [&](Strip& s) {      // the colour alone tells it from across the room
    header(s, ST_OFF, m.messageTag, BG);
    icon(s, m.messageOk ? ICON_CHECK : ICON_ALERT, BG);
  });
  seam(0, false);
  says(m.messageHead, {m.messageLine1, m.messageLine2}, H);
  drawn.a = sig;
}

void drawPair(const Model& m, bool full) {
  if (!full && drawn.a == m.pairCode) return;
  region(0, STAGE, SURFACE, [&](Strip& s) {
    header(s, ST_OK, "Bluetooth");
    centred(s, fontNumber, W / 2, STAGE / 2 + 22, m.pairCode.c_str(), TEXT);
  });
  seam(0, false);
  says("Pair this device.", {"Type this code on your phone or computer."}, H);
  drawn.a = m.pairCode;
}

void drawUpdate(const Model& m, bool full) {
  if (!full && drawn.n1 == m.updatePercent) return;
  auto stage = [&](Strip& s) {
    header(s, ST_OK, "Update");
    centred(s, fontNumber, W / 2, STAGE / 2 + 22, (std::to_string(m.updatePercent) + "%").c_str(), TEXT);
  };
  if (full) region(0, STAGE, SURFACE, stage);
  else region(STAGE / 2 - 30, STAGE / 2 + 30, SURFACE, stage);
  seam((int)((long)W * m.updatePercent / 100));
  if (full) says("Updating.", {"Do not unplug it. It restarts by itself."}, H);
  drawn.n1 = m.updatePercent;
}

// ---- touch -----------------------------------------------------------------

// Target under a point: 0..2 the keys, 0 the room on Idle, 1 the bar over a list, 3 the cover and
// the text under it, 10.. list rows, -1 none.
int targetAt(const Model& m, int x, int y) {
  switch (m.screen) {
    case SETUP:
      return (m.setupLeaves && y < 68 && x >= W / 2) ? 1 : -1;
    case MENU: {
      if (y < BAR_H) return 1;
      int row = (y - BAR_H) / ROW_H;
      return row < (int)m.menu.size() ? 10 + row : -1;
    }
    case IDLE:
      return (!m.gamesOnly && y >= ROOM_Y) ? 0 : -1;
    case PLAYING: {
      int t = (y >= KEYS_Y) ? x * 3 / W : 3;
      return (m.skips || t == 1 || t == 3) ? t : -1;
    }
    case GAME: {
      int t = (y >= KEYS_Y) ? x * 3 / W : 3;
      return (t == 1 || (m.otherRuns && t != 2)) ? t : -1;
    }
    case ROOMS: {
      if (y < BAR_H) return 1;
      int row = (y - BAR_H) / ROW_H;
      if (row < rowsPerPage(m)) return 10 + row;
      int t = x * 3 / W;
      return (pageCount(m) > 1 && t != 1) ? t : -1;
    }
    case WRITE:
      return (y >= KEYS_Y) ? 1 : -1;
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
    else if (drawn.screen != ROOMS && m.roomSelected >= 0) roomPage = m.roomSelected / rowsPerPage(m);
    drawn = Drawn();
  }
  switch (m.screen) {
    case BOOT: drawBoot(m, full); break;
    case SETUP: drawSetup(m, full); break;
    case IDLE: drawIdle(m, full); break;
    case PLAYING:
    case GAME: drawPlaying(m, full, now); break;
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
    case ROOMS:
      if (t >= 10) {
        e = pick(m, roomPage * rowsPerPage(m) + (t - 10));
      } else if (t == 1) e.action = A_BACK;
      else if (t == 0 && roomPage > 0) roomPage--;
      else if (t == 2 && roomPage < pageCount(m) - 1) roomPage++;
      break;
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
  if (m.screen == ROOMS && !back) roomPage = row / rowsPerPage(m);
  if (press) e = back ? Event{A_BACK, 0} : pick(m, row);
  return e;
}

}  // namespace ui
