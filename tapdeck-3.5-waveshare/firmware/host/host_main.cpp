// Host harness: builds the hardware-free parts of the firmware on a PC, renders every
// screen to an image and runs the parser checks.   make -C host && host/run_tests.sh
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "../tapdeck/art.h"
#include "../tapdeck/arturl.h"
#include "../tapdeck/boardmark.h"
#include "../tapdeck/covers.h"
#include "../tapdeck/gfx.h"
#include "../tapdeck/ndef.h"
#include "../tapdeck/sharelink.h"
#include "../tapdeck/songs.h"
#include "../tapdeck/text.h"
#include "../tapdeck/topology.h"
#include "../tapdeck/track.h"
#include "../tapdeck/ui.h"
#include "../tapdeck/zapmsg.h"

static uint16_t fb[gfx::W * gfx::H];
static int tooEarly;           // drawn in the cover's place while a cover was let in

namespace gfx {
void lcdPush(int x, int y, int w, int h, const uint16_t* px) {
  if (y < ui::ART_Y + ui::ART_SIZE && ui::artEpoch() >= 0) tooEarly++;
  for (int j = 0; j < h; j++)
    for (int i = 0; i < w; i++) {
      int X = x + i, Y = y + j;
      if (X >= 0 && X < W && Y >= 0 && Y < H) fb[Y * W + X] = px[j * w + i];
    }
}
}  // namespace gfx

static void savePpm(const std::string& path) {
  FILE* f = fopen(path.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", gfx::W, gfx::H);
  for (int i = 0; i < gfx::W * gfx::H; i++) {
    uint16_t c = fb[i];
    uint8_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
    uint8_t rgb[3] = {(uint8_t)((r << 3) | (r >> 2)), (uint8_t)((g << 2) | (g >> 4)), (uint8_t)((b << 3) | (b >> 2))};
    fwrite(rgb, 1, 3, f);
  }
  fclose(f);
}

static size_t fileRead(void* ctx, uint8_t* buf, size_t n) {
  FILE* f = (FILE*)ctx;
  if (!buf) return fseek(f, (long)n, SEEK_CUR) == 0 ? n : 0;
  return fread(buf, 1, n, f);
}

// Like a network connection: gives the file in pieces, often fewer bytes than were asked for.
static size_t pieceRead(void* ctx, uint8_t* buf, size_t n) {
  static unsigned turn = 0;
  size_t most = 1 + (turn++ * 37) % 300;
  return fileRead(ctx, buf, n < most ? n : most);
}

static bool hostPush(void*, int x, int y, int w, int h, const uint16_t* px) {
  gfx::lcdPush(x, y, w, h, px);
  return true;
}

static int drawArt(const char* jpg, art::ReadFn read = fileRead) {
  FILE* f = fopen(jpg, "rb");
  if (!f) return -2;
  int rc = art::drawJpeg(read, f, hostPush, nullptr, ui::ART_X, ui::ART_Y, ui::ART_SIZE);
  fclose(f);
  return rc;
}

static void shot(const ui::Model& m, const std::string& path, const char* jpg = nullptr, uint32_t now = 400) {
  ui::invalidate();
  ui::render(m, now);
  if (jpg) drawArt(jpg);
  savePpm(path);
}

// Wraps a text the way a speaker does: `times` layers of escapes.
static std::string wrapped(std::string s, int times) {
  while (times--) s = text::xmlEscape(s);
  return s;
}

static bool keepRow(void*, int, int y, int w, int h, const uint16_t* px) {
  for (int i = 0; i < h; i++)
    if (!covers::row(y + i, w, px + i * w)) return false;
  return true;
}

int main(int argc, char** argv) {
  std::string cmd = argc > 1 ? argv[1] : "";
  covers::testPlace(ui::ART_SIZE == 192 ? 0x20000 : 0x80000);       // 128 KB on the 2.8" board; the others have far more
  if (cmd == "share" && argc > 2) {
    sharelink::Item it;
    if (!sharelink::parse(argv[2], it)) { printf("NONE\n"); return 0; }
    int sn[2];
    int n = sharelink::serviceNumbers(it.service, sn);
    printf("%s\n", sharelink::enqueueUri(it).c_str());
    for (int i = 0; i < n; i++) printf("%d\n%s\n", sn[i], sharelink::metadata(it, sn[i]).c_str());
    return 0;
  }
  // The network task draws the cover as soon as it is let in, beside the screen task: not before that
  // is done with the place.
  if (cmd == "wipe") {
    ui::Model m;
    m.title = "A Song";
    for (ui::Screen s : {ui::PLAYING, ui::GAME}) {
      m.screen = ui::MESSAGE;
      ui::render(m, 0);
      int before = ui::artEpoch();
      m.screen = s;
      tooEarly = 0;
      ui::render(m, 0);
      printf("%d %s ", tooEarly, ui::artEpoch() > before ? "new" : "old");
    }
    printf("\n");
    return 0;
  }
  if (cmd == "from" && argc > 3) {           // is what plays from this card?
    sharelink::Item it;
    printf("%s\n", sharelink::parse(argv[2], it) && sharelink::isAt(it, argv[3]) ? "yes" : "no");
    return 0;
  }
  if (cmd == "ndef" && argc > 2) {
    std::vector<uint8_t> tlv = zapmsg::isGame(argv[2]) ? ndef::buildTextTlv(argv[2]) : ndef::buildUriTlv(argv[2]);
    for (uint8_t b : tlv) printf("%02X", b);
    printf("\n");
    size_t off = 0, len = 0;
    std::string uri;
    // pretend page 4.. also has a lock control TLV in front, as NTAG215/216 tags do
    std::vector<uint8_t> mem = {0x01, 0x03, 0xA0, 0x0C, 0x34};
    mem.insert(mem.end(), tlv.begin(), tlv.end());
    int r = ndef::findMessage(mem.data(), mem.size(), off, len);
    bool ok = r == 1 && off + len <= mem.size() && ndef::content(mem.data() + off, len, uri) != ndef::NOTHING;
    printf("%s\n", ok ? uri.c_str() : "FAIL");
    return 0;
  }
  // What a card is for: the message on it as hex digits.
  if (cmd == "card" && argc > 2) {
    std::vector<uint8_t> msg;
    unsigned b;
    for (const char* p = argv[2]; sscanf(p, "%2x", &b) == 1; p += 2) msg.push_back((uint8_t)b);
    std::string what;
    static const char* const kinds[] = {"nothing", "link", "game", "text"};
    ndef::Kind k = ndef::content(msg.data(), msg.size(), what);
    printf("%s %s\n", kinds[k], what.c_str());
    return 0;
  }
  // A message from Zaparoo, and the picture in it when there is one.
  if (cmd == "zap" && argc > 2) {
    zapmsg::Reader r;
    zapmsg::Base64 b64;
    r.begin();
    std::string picture;
    for (const char* p = argv[2]; *p; p++) {
      int b;
      if (r.feed(*p) && (b = b64.feed(*p)) >= 0) picture += (char)b;
    }
    const zapmsg::Message& m = r.message();
    printf("%s %s%s|%s|%s|%s|%s|%s|%s|%s|%s|%s|%s\n", r.done() ? "whole" : "cut", m.id.c_str(), m.method.c_str(), m.failed ? "failed" : "", m.category.c_str(),
           m.title.c_str(), m.system.c_str(), m.mediaId.c_str(), m.script.c_str(), m.slot.c_str(), m.reason.c_str(), m.pictureType.c_str(), picture.c_str());
    return 0;
  }
  if (cmd == "zapsend" && argc > 2) {        // the frame that starts a game, as hex digits, and the text in it
    std::string f = zapmsg::frame(zapmsg::TEXT, zapmsg::request("run", "run", "{\"text\":" + zapmsg::quote(argv[2]) + "}"), 0x01020304);
    size_t head = (f[1] & 127) == 126 ? 8 : 6;
    for (size_t i = 0; i < head; i++) printf("%02X", (uint8_t)f[i]);
    printf("\n");
    for (size_t i = head; i < f.size(); i++) putchar(f[i] ^ f[head - 4 + (i - head) % 4]);
    printf("\n");
    return 0;
  }
  if (cmd == "game" && argc > 2) {
    printf("%s %s\n", zapmsg::isGame(argv[2]) ? "game" : "no", zapmsg::nameOf(argv[2]).c_str());
    return 0;
  }
  if (cmd == "mister" && argc > 2) {
    std::string host;
    uint16_t port;
    if (zapmsg::address(argv[2], host, port)) printf("%s %d\n", host.c_str(), (int)port); else printf("NONE\n");
    return 0;
  }
  // A cover that is not square, shown whole: this file with its width and height divided. The decoder
  // does not mind, and the picture's place is what counts here.
  if (cmd == "whole" && argc > 4) {
    FILE* f = fopen(argv[2], "rb");
    if (!f) return 2;
    struct Bytes { std::string data; size_t at; } jpg = {"", 0};
    char buf[512];
    for (size_t n; (n = fread(buf, 1, sizeof(buf), f)) > 0;) jpg.data.append(buf, n);
    fclose(f);
    for (size_t i = 2; i + 9 < jpg.data.size(); i += 2 + ((uint8_t)jpg.data[i + 2] << 8 | (uint8_t)jpg.data[i + 3]))
      if ((uint8_t)jpg.data[i + 1] == 0xC0) {
        for (int k : {0, 1}) {               // height, then width
          int size = ((uint8_t)jpg.data[i + 5 + 2 * k] << 8 | (uint8_t)jpg.data[i + 6 + 2 * k]) / atoi(argv[k ? 3 : 4]);
          jpg.data[i + 5 + 2 * k] = (char)(size >> 8);
          jpg.data[i + 6 + 2 * k] = (char)size;
        }
        break;
      }
    auto read = [](void* ctx, uint8_t* out, size_t n) {
      Bytes* b = (Bytes*)ctx;
      if (n > b->data.size() - b->at) n = b->data.size() - b->at;
      if (out) memcpy(out, b->data.data() + b->at, n);
      b->at += n;
      return n;
    };
    const uint16_t untouched = 0xF81F;
    for (uint16_t& p : fb) p = untouched;
    int rc = art::drawJpeg(read, &jpg, hostPush, nullptr, ui::ART_X, ui::ART_Y, ui::ART_SIZE, true);
    int x0 = gfx::W, y0 = gfx::H, x1 = -1, y1 = -1, missed = 0;
    for (int y = 0; y < gfx::H; y++)
      for (int x = 0; x < gfx::W; x++) {
        bool in = x >= ui::ART_X && x < ui::ART_X + ui::ART_SIZE && y >= ui::ART_Y && y < ui::ART_Y + ui::ART_SIZE;
        uint16_t c = fb[y * gfx::W + x];
        if (in != (c != untouched)) missed++;
        if (!in || c == gfx::BG || c == untouched) continue;
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
      }
    auto part = [](int n) { return (n * 100 + ui::ART_SIZE / 2) / ui::ART_SIZE; };
    printf("rc=%d wrong=%d, in hundredths: from %d %d, size %d %d\n", rc, missed, part(x0 - ui::ART_X), part(y0 - ui::ART_Y), part(x1 - x0 + 1), part(y1 - y0 + 1));
    return 0;
  }
  // What is shown for a source: source <address> <description> [name [room [icon]]], the last three as asked for apart.
  if (cmd == "source" && argc > 3) {
    sonos::Track t;
    t.number = 1;
    sonos::readTrack(argv[3], argv[2], t);
    if (argc > 4) sonos::nameTrack(t, argv[4], argc > 5 ? argv[5] : "", argc > 6 ? argv[6] : "");
    static const char* const icons[] = {"-", "amp", "turntable", "disc", "tv", "radio", "computer", "phone"};
    printf("%s|%s|%s|%s|%s|%d|%s\n", sonos::sourceLabel(t.source), t.title.c_str(), t.artist.c_str(), t.album.c_str(), t.artPath.c_str(), t.number, icons[(int)t.icon]);
    return 0;
  }
  // What a tap means on the Game and Playing screens: on the three keys, then on the cover.
  if (cmd == "taps") {
    static const char* const names[] = {"-", "prev", "toggle", "next", "rooms", "pick", "back", "cancel", "game", "music", "stop", "menu"};
    for (ui::Screen screen : {ui::GAME, ui::PLAYING})
      for (bool both : {false, true}) {
        ui::Model m;
        m.screen = screen;
        m.otherRuns = both;
        for (int i = 0; i < 4; i++) {
          int x = i < 3 ? gfx::W * (2 * i + 1) / 6 : gfx::W / 2, y = i < 3 ? gfx::H - 20 : gfx::H / 4;
          ui::touch(m, true, x, y);
          printf("%s ", names[ui::touch(m, false, x, y).action]);
        }
        printf(both ? "\n" : "| ");
      }
    ui::Model m;                             // and with a line-in, which has nothing to skip to
    m.screen = ui::PLAYING;
    m.skips = false;
    for (int i = 0; i < 4; i++) {
      ui::touch(m, true, i < 3 ? gfx::W * (2 * i + 1) / 6 : gfx::W / 2, i < 3 ? gfx::H - 20 : gfx::H / 4);
      printf("%s ", names[ui::touch(m, false, 0, 0).action]);
    }
    printf("\n");
    return 0;
  }
  // Taps on the list of <n> rooms, the third of them chosen: x y x y ... What each one does, and the page after it.
  if (cmd == "rooms" && argc > 2) {
    static const char* const names[] = {"-", "prev", "toggle", "next", "rooms", "pick", "back", "cancel", "game", "music", "stop"};
    ui::Model m;
    m.screen = ui::ROOMS;
    for (int i = 0; i < atoi(argv[2]); i++) m.rooms.push_back("Room " + std::to_string(i));
    m.roomSelected = 2;
    ui::render(m, 0);
    for (int i = 3; i + 1 < argc; i += 2) {
      ui::touch(m, true, atoi(argv[i]), atoi(argv[i + 1]));
      ui::render(m, 0);
      ui::Event e = ui::touch(m, false, 0, 0);
      ui::render(m, 0);
      printf("%s", names[e.action]);
      if (e.action == ui::A_PICK_ROOM) printf(" %d", e.index);
      printf("/");
    }
    printf("\n");
    return 0;
  }
  // A finger down the middle of a menu of <n> rows: what is there, and how many pixels of it. "stale" when a
  // row that goes away leaves something behind.
  if (cmd == "menu" && argc > 2) {
    const std::vector<ui::Row> all = {{ui::I_ROOM, "Room", "Room 2", false}, {ui::I_GAME, "Show game", "A Game", false},
                                      {ui::I_BRIGHTNESS, "Brightness", "High", false}, {ui::I_USE, "Use for", "Both", false}, {ui::I_WIFI, "Wi-Fi", "Home", false},
                                      {ui::I_SHUFFLE, "Shuffle", "On", false}};
    ui::Model m;
    m.screen = ui::MENU;
    m.menuTitle = "Menu";
    m.menu.assign(all.begin(), all.begin() + atoi(argv[2]));
    ui::render(m, 0);
    std::string last;
    int tall = 0;
    for (int y = 0; y <= gfx::H; y++) {
      std::string at;
      if (y < gfx::H) {
        ui::touch(m, true, gfx::W / 2, y);
        ui::Event e = ui::touch(m, false, 0, 0);
        at = e.action == ui::A_BACK ? "back" : e.action == ui::A_PICK_ITEM ? "row " + std::to_string(e.index) : "-";
      }
      if (at != last && !last.empty()) { printf("%s: %d/", last.c_str(), tall); tall = 0; }
      last = at;
      tall++;
    }
    m.menu.pop_back();
    ui::render(m, 0);
    std::vector<uint16_t> had(fb, fb + gfx::W * gfx::H);
    ui::invalidate();
    ui::render(m, 0);
    printf(memcmp(had.data(), fb, sizeof(fb)) ? "stale\n" : "\n");
    return 0;
  }
  // The knob, from the Playing screen on: knob <n rooms> and then how far it is turned, or p for a press.
  // Screens follow each other as in main.cpp. Prints what each step did, and where Back or a pick leads;
  // "stale" when the screen is not what it would be if all of it was drawn anew.
  if (cmd == "knob" && argc > 2) {
    static const char* const items[] = {"room", "game", "music", "use", "wifi", "for music", "for games", "for both", "new wifi",
                                        "brightness", "high", "medium", "low", "night", "shuffle"};
    ui::Model m;
    m.screen = ui::PLAYING;
    m.menuTitle = "Menu";
    m.menu = {{ui::I_ROOM, "Room", "Room 2", false}, {ui::I_BRIGHTNESS, "Brightness", "High", false}, {ui::I_USE, "Use for", "Both", false}, {ui::I_WIFI, "Wi-Fi", "Home", false}};
    for (int i = 0; i < atoi(argv[2]); i++) m.rooms.push_back("Room " + std::to_string(i));
    m.roomSelected = 2;
    ui::render(m, 0);
    for (int i = 3; i < argc; i++) {
      std::string a = argv[i];
      if (a == "touch") {                    // a finger on the bar over the list, taken off elsewhere
        ui::touch(m, true, gfx::W - 20, 20);
        ui::touch(m, true, gfx::W - 20, gfx::H / 2);
        ui::touch(m, false, 0, 0);
        continue;
      }
      ui::Event e = ui::knob(m, a == "p" ? 0 : atoi(a.c_str()), a == "p");
      if (e.action == ui::A_OPEN_MENU) { printf("menu/"); m.screen = ui::MENU; }
      else if (e.action == ui::A_BACK) { printf("back/"); m.screen = m.screen == ui::ROOMS ? ui::MENU : ui::PLAYING; }
      else if (e.action == ui::A_PICK_ROOM) { printf("pick %d/", e.index); m.screen = ui::PLAYING; }
      else if (e.action == ui::A_PICK_ITEM) {
        printf("%s/", items[e.index]);
        if (e.index == ui::I_ROOM) m.screen = ui::ROOMS;
        else if (e.index == ui::I_USE) {
          m.menuTitle = "Use for";
          m.menu = {{ui::I_FOR_MUSIC, "Music", "", false}, {ui::I_FOR_GAMES, "Games", "", false}, {ui::I_FOR_BOTH, "Both", "", true}};
        } else if (e.index == ui::I_BRIGHTNESS || e.index >= ui::I_BRIGHT_HIGH) {      // a level is taken at once, and its page stays
          int level = e.index == ui::I_BRIGHTNESS ? 0 : e.index - ui::I_BRIGHT_HIGH;
          m.menuTitle = "Brightness";
          m.menu = {{ui::I_BRIGHT_HIGH, "High", "", level == 0}, {ui::I_BRIGHT_MEDIUM, "Medium", "", level == 1},
                    {ui::I_BRIGHT_LOW, "Low", "", level == 2}, {ui::I_BRIGHT_NIGHT, "Night", "", level == 3}};
        }
      } else if (e.action != ui::A_NONE) printf("?/");
      ui::render(m, 0);
      std::vector<uint16_t> had(fb, fb + gfx::W * gfx::H);
      ui::invalidate();
      ui::render(m, 0);
      if (memcmp(had.data(), fb, sizeof(fb)) != 0) printf("stale/");
    }
    printf("\n");
    return 0;
  }
  if (cmd == "mark" && argc > 3) {           // is this firmware file for the board with this id?
    std::string mark = std::string("TAPDECK-BOARD=") + argv[3] + ";";
    MarkFinder m(mark.c_str());
    FILE* f = fopen(argv[2], "rb");
    if (!f) return 2;
    uint8_t buf[101];                        // odd piece size on purpose
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) m.feed(buf, n);
    fclose(f);
    printf("%s\n", m.found() ? "yes" : "no");
    return 0;
  }
  if (cmd == "topo" && argc > 2) {
    FILE* f = fopen(argv[2], "rb");
    sonos::TopologyParser p;
    char buf[37];   // odd chunk size on purpose
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) p.feed(buf, n);
    fclose(f);
    for (const sonos::Room& r : p.finish())
      printf("%s|%s|%s|%s|%s\n", r.name.c_str(), r.uuid.c_str(), r.ip.c_str(), r.coordinatorUuid.c_str(), r.coordinatorIp.c_str());
    return 0;
  }
  if (cmd == "xml" && argc > 2) {
    FILE* f = fopen(argv[2], "rb");
    std::string s; char buf[512]; size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) s.append(buf, n);
    fclose(f);
    std::string v, meta;
    for (const char* t : {"Track", "TrackDuration", "RelTime"}) { text::xmlTag(s, t, v); printf("%s=%s\n", t, v.c_str()); }
    text::xmlTag(s, "TrackDuration", v); printf("seconds=%d\n", text::hmsToSeconds(v));
    text::xmlTag(s, "TrackMetaData", meta); meta = text::xmlUnescape(meta);
    for (const char* t : {"dc:title", "dc:creator", "upnp:album", "upnp:albumArtURI"}) { v.clear(); text::xmlTag(meta, t, v); printf("%s=%s\n", t, text::xmlUnescape(v).c_str()); }
    return 0;
  }
  // An event as a speaker sends it, with names made up here, given to the parser in odd pieces.
  if (cmd == "event") {
    auto didl = [](const char* title, const char* album, const char* art) {
      return std::string("<DIDL-Lite><item><dc:title>") + wrapped(title, 1) + "</dc:title><dc:creator>Some Band</dc:creator>" +
             (*album ? "<upnp:album>" + wrapped(album, 1) + "</upnp:album>" : "") + (*art ? "<upnp:albumArtURI>" + wrapped(art, 1) + "</upnp:albumArtURI>" : "") + "</item></DIDL-Lite>";
    };
    std::string state = "<Event xmlns:r=\"x\"><InstanceID val=\"0\"><TransportState val=\"PLAYING\"/><CurrentPlayMode val=\"" + std::string(argc > 2 ? argv[2] : "NORMAL") + "\"/><NumberOfTracks val=\"12\"/>"
                        "<CurrentTrack val=\"7\"/><CurrentTrackURI val=\"" + wrapped("x-sonos-http:a&b.mp4", 1) + "\"/><CurrentTrackDuration val=\"0:03:27\"/>"
                        "<CurrentTrackMetaData val=\"" + wrapped(didl("Fast & <Loud>", "The \"Album\"", "/getaa?s=1&u=a"), 1) + "\"/>"
                        "<r:NextTrackURI val=\"x-sonos-http:next.mp4\"/><r:NextTrackMetaData val=\"" + wrapped(didl("Next", "", ""), 1) + "\"/>"
                        "<r:EnqueuedTransportURI val=\"" + wrapped("x-rincon-cpcontainer:1004206calbum%3a12?a&b", 1) + "\"/>"
                        "<AVTransportURI val=\"" + std::string(argc > 3 ? argv[3] : "x-rincon-queue:R#0") + "\"/></InstanceID></Event>";
    std::string body = "<e:propertyset xmlns:e=\"y\"><e:property><LastChange>" + wrapped(state, 1) + "</LastChange></e:property></e:propertyset>";
    sonos::EventParser p;
    for (size_t i = 0; i < body.size(); i += 37) p.feed(body.data() + i, body.size() - i < 37 ? body.size() - i : 37);
    sonos::Event e = p.finish();
    printf("%d|%d|%d|%s|%s|%s|%s|%s|%s\n", e.transport, e.track.number, e.track.duration, e.track.title.c_str(), e.track.artist.c_str(),
           e.track.album.c_str(), e.track.artPath.c_str(), e.next.artPath.c_str(), e.from.c_str());
    if (argc > 2) printf("%d of %d\n", (int)e.order, e.songs);
    return 0;
  }
  // What the speaker is told when shuffle is turned on and off, for each way it may play.
  if (cmd == "modes") {
    for (int i = 2; i < argc; i++) printf("%s %s/", sonos::playMode(argv[i], true), sonos::playMode(argv[i], false));
    printf("\n");
    return 0;
  }
  // Next and Previous. Steps: n and p for a tap, a number for as many ms to wait, =N when the speaker says
  // it plays song N, ! when it refuses the last one. Prints the song on the screen after each tap, and
  // where the speaker is sent. A queue of `argv[2]` songs, a minus for one that starts over.
  if (cmd == "skip" && argc > 3) {
    songs::Skip skip;
    const int count = abs(atoi(argv[2]));
    const bool round = argv[2][0] == '-';
    int playing = atoi(argv[3]), sent = 0;
    uint32_t now = 0xFFFFFF00u;                      // the clock starts over on the way
    auto pass = [&]() {
      skip.plays(playing, now);
      if (!skip.due(now)) return;
      int to = skip.take(playing, now);
      if (to) printf("[%d] ", sent = to); else printf("[-] ");
    };
    for (int i = 4; i < argc; i++) {
      std::string a = argv[i];
      if (a == "n" || a == "p") {
        int to = songs::beside(skip.place() ? skip.place() : playing, a == "n" ? 1 : -1, count, round);
        if (to) skip.go(to, now);
        printf("%d ", skip.place());
      } else if (a[0] == '=') { playing = atoi(a.c_str() + 1); pass(); }
      else if (a == "!") skip.refused(sent);
      else for (int ms = atoi(a.c_str()); ms > 0; ms -= 20) { now += 20; pass(); }
    }
    printf("shows %d\n", skip.place() ? skip.place() : playing);
    return 0;
  }
  // The list of songs: what was put in comes out, also after others were forgotten.
  if (cmd == "songs") {
    songs::List l;
    sonos::Track t;
    int bad = 0;
    for (int at = 1; at < 400; at++) {
      for (int p = at > 6 ? at - 6 : 1; p <= at + 6; p++) {
        if (l.asked(p)) continue;
        t = sonos::Track();
        if (p < 350) { t.title = "Song " + std::to_string(p); t.album = p % 3 ? "Album" : ""; t.artPath = "/art/" + std::to_string(p); t.duration = p; }
        l.put(p, t);
      }
      l.trim(at - 5, at + 5, 7);
      for (int p = 1; p < 420; p++) {
        bool in = (p >= at - 5 && p <= at + 5) || p == 7, song = in && p < 350;
        if (l.asked(p) != in || l.get(p, t) != song || l.is(p, "Song " + std::to_string(p)) != song) bad++;
        else if (song && (t.number != p || t.duration != p || t.artist != "" || t.album != (p % 3 ? "Album" : "") || t.artPath != "/art/" + std::to_string(p))) bad++;
      }
    }
    l.clear();
    printf("wrong: %d, empty: %d\n", bad, l.empty());
    return 0;
  }
  // How far a cover is from itself once it was kept in a quarter of the memory: the mean over all
  // pixels, each colour counted from 0 to 255.
  if (cmd == "keep" && argc > 2) {
    FILE* f = fopen(argv[2], "rb");
    if (!f) return 2;
    drawArt(argv[2]);
    std::vector<uint16_t> before(fb, fb + gfx::W * gfx::H);
    if (!covers::begin(ui::ART_SIZE) || !covers::start("a")) return 2;
    int rc = art::drawJpeg(fileRead, f, keepRow, nullptr, 0, 0, ui::ART_SIZE);
    fclose(f);
    bool drawn = covers::finish() && covers::draw("a", hostPush, nullptr, ui::ART_X, ui::ART_Y);
    long off = 0;
    for (int i = 0; i < gfx::W * gfx::H; i++) {
      uint16_t a = before[i], b = fb[i];
      off += abs((a >> 11) - (b >> 11)) * 8 + abs(((a >> 5) & 63) - ((b >> 5) & 63)) * 4 + abs((a & 31) - (b & 31)) * 8;
    }
    printf("rc=%d drawn=%d close=%s\n", rc, drawn, off < 3L * 3 * ui::ART_SIZE * ui::ART_SIZE ? "yes" : "no");
    return 0;
  }
  // Many covers one after the other, as while music plays: those to keep must stay whole, with their
  // neighbours in the flash replaced all the time, and none may show another one's picture.
  if (cmd == "store") {
    const int size = ui::ART_SIZE;
    if (!covers::begin(size)) return 2;
    int room = covers::room(), bad = 0;
    auto color = [](int n, int y) { return (uint16_t)((n * 2654435761u >> 16) ^ (y / 4 * 73)); };       // one per line of squares
    auto take = [&](int n, int rows) {
      std::vector<uint16_t> r(size);
      if (!covers::start("cover " + std::to_string(n))) return false;
      for (int y = 0; y < rows; y++) {
        for (uint16_t& p : r) p = color(n, y);
        if (!covers::row(y, size, r.data())) return false;
      }
      return covers::finish();
    };
    auto good = [&](int n) {
      for (uint16_t& p : fb) p = 0;
      if (!covers::draw("cover " + std::to_string(n), hostPush, nullptr, 0, 0)) return false;
      for (int y = 0; y < size && y < gfx::H; y++)
        for (int x = 0; x < size && x < gfx::W; x++)
          if (fb[y * gfx::W + x] != color(n, y)) return false;
      return true;
    };
    int side = room < 7 ? (room - 1) / 2 : 3;
    for (int now = 10, turn = 0; turn < 300; turn++) {
      now += turn % 11 == 10 ? -1 : turn % 37 == 36 ? 20 : 1;                // on, sometimes back, sometimes far
      std::vector<std::string> names;
      for (int n = now - side; n <= now + side; n++) names.push_back("cover " + std::to_string(n));
      covers::keep(names);
      if (turn % 5 == 4) take(now + 100, size / 2 - 3);                     // one that is cut short
      for (int n = now - side; n <= now + side; n++)
        if (!covers::have("cover " + std::to_string(n)) && !take(n, size)) bad++;
      for (int n = now - side; n <= now + side; n++) bad += !good(n);
    }
    printf("room for 7: %s, wrong: %d\n", room >= 7 ? "yes" : "no", bad);
    return 0;
  }
  // The addresses a cover is asked for at, one per line, in the order they are tried.
  if (cmd == "cover" && argc > 3) {
    for (int attempt = 0;; attempt++) {
      std::string url = arturl::sized(argv[2], atoi(argv[3]), attempt);
      if (url.empty()) return 0;
      printf("%s\n", url.c_str());
    }
  }
  if (cmd == "url" && argc > 2) {
    text::Url u;
    if (!text::splitUrl(argv[2], u)) { printf("NONE\n"); return 0; }
    printf("%s %s %d %s\n", u.secure ? "https" : "http", u.host.c_str(), (int)u.port, u.path.c_str());
    return 0;
  }
  if (cmd == "art" && argc > 3) {
    memset(fb, 0, sizeof(fb));
    int rc = drawArt(argv[2], argc > 4 ? pieceRead : fileRead);     // art <jpg> <ppm> pieces
    savePpm(argv[3]);
    printf("rc=%d\n", rc);
    return rc == 0 ? 0 : 1;
  }
  // One screen, for the pictures on the web site (tools/site_images.py):
  //   screen <out.ppm> idle
  //   screen <out.ppm> playing|paused|volume <cover.jpg> <title> <artist> <album> <position s> <duration s>
  if (cmd == "screen" && argc > 3) {
    ui::Model m;
    m.status = ui::ST_OK; m.statusText = "Ready"; m.room = "Living Room"; m.address = "tapdeck.local  192.168.1.57";
    std::string what = argv[3];
    if (what == "idle") { m.screen = ui::IDLE; shot(m, argv[2]); return 0; }
    if (argc < 10) return 2;
    m.screen = ui::PLAYING; m.transport = what == "paused" ? ui::PAUSED : ui::RUNNING;
    m.title = argv[5]; m.artist = argv[6]; m.album = argv[7]; m.position = atoi(argv[8]); m.duration = atoi(argv[9]);
    if (what == "volume") { m.volumeShown = true; m.volume = 34; }
    shot(m, argv[2], argv[4]);
    return 0;
  }
  if (cmd == "ui" && argc > 2) {
    std::string out = argv[2];
    const char* jpg = argc > 3 ? argv[3] : nullptr;
    ui::Model m;
    m.screen = ui::BOOT; m.status = ui::ST_MUTED; m.statusText = "Starting";
    shot(m, out + "/boot.ppm");
    m.screen = ui::SETUP; m.apName = "TapDeck-Setup"; m.apPage = "http://192.168.4.1";
    shot(m, out + "/setup.ppm");
    m.screen = ui::IDLE; m.status = ui::ST_OK; m.statusText = "Ready"; m.room = "Living Room"; m.address = "tapdeck.local  192.168.100.157";
    shot(m, out + "/idle.ppm");
    m.screen = ui::PLAYING; m.title = "Glass Harbor"; m.artist = "Low Tide Motel"; m.album = "Paper Rivers";
    m.transport = ui::RUNNING; m.position = 83; m.duration = 221;
    shot(m, out + "/playing.ppm", jpg);
    m.transport = ui::PAUSED; m.title = "A Very Long Song Title That Will Not Fit On One Line"; m.artist = "Bj\xC3\xB6rk & Sigur R\xC3\xB3s";
    shot(m, out + "/paused.ppm", jpg);
    m.title = "Sgt. Pepper's Lonely Hearts Club Band"; m.artist = "The Beatles"; m.album = "Sgt. Pepper's Lonely Hearts Club Band (Remastered)";
    shot(m, out + "/long2.ppm", jpg);
    m.title = "Come Together"; m.album = "Abbey Road (Super Deluxe Edition)";
    shot(m, out + "/long3.ppm", jpg);
    ui::touch(m, true, 40, 450);
    shot(m, out + "/pressed.ppm", jpg);
    ui::touch(m, false, 40, 450);
    m.transport = ui::LOADING;
    shot(m, out + "/loading.ppm", jpg);
    m.transport = ui::PAUSED;
    m.title.clear(); m.artist.clear();
    shot(m, out + "/noart.ppm");
    m.title = "Turntable"; m.artist = "Living Room"; m.album.clear(); m.source = "Line-in"; m.skips = false; m.transport = ui::RUNNING; m.position = m.duration = 0;
    for (m.icon = 1; m.icon <= 7; m.icon++) shot(m, out + "/icon" + std::to_string(m.icon) + ".ppm");
    m.icon = 2;
    shot(m, out + "/linein.ppm");
    m.icon = 0; m.source.clear(); m.skips = true; m.transport = ui::PAUSED;
    m.screen = ui::GAME; m.title = "Moon Patrol Deluxe"; m.artist = "Super Nintendo"; m.album = "MiSTer"; m.position = m.duration = 0;
    shot(m, out + "/game_noart.ppm");
    m.otherRuns = true;
    shot(m, out + "/game.ppm", jpg);
    m.stopSure = true; m.title = "The Very Long Adventures of a Small Robot: Second Quest";
    shot(m, out + "/game_stop.ppm", jpg);
    m.volumeShown = true; m.volume = 34; m.stopSure = false;
    shot(m, out + "/game_volume.ppm", jpg);
    m.volumeShown = false; m.otherRuns = false;
    m.gamesOnly = true; m.screen = ui::IDLE; m.room = "mister.local";
    shot(m, out + "/idle_games.ppm");
    m.gamesOnly = false; m.room = "Living Room";
    m.screen = ui::ROOMS; m.rooms = {"Bedroom", "Kitchen", "Living Room", "Office", "Patio", "Studio"}; m.roomSelected = 2;
    shot(m, out + "/rooms.ppm");
    m.rooms.insert(m.rooms.end(), {"Terrace", "Den", "Garage", "Guest Room"});
    shot(m, out + "/rooms_more.ppm");
    m.rooms = {"Bedroom", "Kitchen", "Living Room", "Office", "Patio", "Studio"}; m.roomSelected = 2;
    auto byKnob = [&]() { ui::Model p; p.screen = ui::PLAYING; ui::render(p, 0); ui::knob(p, 0, true); };       // it was opened with the knob: that shows where it is
    m.menuTitle = "Menu"; m.menuFoot = {m.address, "Version 1.2.3"};
    m.menu = {{ui::I_ROOM, "Room", "Living Room", false}, {ui::I_SHUFFLE, "Shuffle", "Off", false}, {ui::I_BRIGHTNESS, "Brightness", "High", false}, {ui::I_WIFI, "Wi-Fi", "Home", false}};
    m.screen = ui::MENU;
    byKnob();
    shot(m, out + "/menu.ppm");
    ui::knob(m, 1, false);
    m.menu[1].value = "On";
    shot(m, out + "/menu_shuffle.ppm");
    ui::knob(m, 9, false);
    shot(m, out + "/menu_back.ppm");
    m.menu = {{ui::I_ROOM, "Room", "Upstairs Guest Room and the Hall", false}, {ui::I_SHUFFLE, "Shuffle", "On", false}, {ui::I_GAME, "Show game", "Moon Patrol Deluxe", false},
              {ui::I_BRIGHTNESS, "Brightness", "Medium", false}, {ui::I_USE, "Use for", "Both", false}, {ui::I_WIFI, "Wi-Fi", "A network with quite a long name", false}};
    byKnob();
    shot(m, out + "/menu_full.ppm");
    m.menuTitle = "Brightness"; m.menuFoot.clear();
    m.menu = {{ui::I_BRIGHT_HIGH, "High", "", false}, {ui::I_BRIGHT_MEDIUM, "Medium", "", true}, {ui::I_BRIGHT_LOW, "Low", "", false}, {ui::I_BRIGHT_NIGHT, "Night", "", false}};
    byKnob();
    shot(m, out + "/menu_brightness.ppm");
    m.menuTitle = "Use for"; m.menuFoot = {"A change restarts the Tap Deck."};
    m.menu = {{ui::I_FOR_MUSIC, "Music", "", false}, {ui::I_FOR_GAMES, "Games", "", false}, {ui::I_FOR_BOTH, "Both", "", true}};
    byKnob();
    shot(m, out + "/menu_use.ppm");
    m.menuTitle = "Wi-Fi"; m.menuFoot = {"Restarts, then waits for your phone on TapDeck-Setup."};
    m.menu = {{ui::I_NEW_WIFI, "New network", "", false}};
    byKnob();
    shot(m, out + "/menu_wifi.ppm");
    m.screen = ui::ROOMS;
    byKnob();
    shot(m, out + "/rooms_knob.ppm");
    m.screen = ui::SETUP; m.setupLeaves = true;
    shot(m, out + "/setup_asked.ppm");
    m.screen = ui::WRITE; m.writeWhat = "Spotify album";
    shot(m, out + "/write.ppm");
    m.screen = ui::MESSAGE; m.messageOk = true; m.messageTag = "Done"; m.messageHead = "Card written."; m.messageLine1 = "Spotify album"; m.messageLine2 = "NTAG215  88 of 504 bytes";
    shot(m, out + "/message_ok.ppm");
    m.screen = ui::PAIR; m.pairCode = "042 917"; shot(m, out + "/pair.ppm");
    m.screen = ui::UPDATE; m.updatePercent = 42; shot(m, out + "/update.ppm");
    m.screen = ui::MESSAGE;
    m.messageOk = false; m.messageTag = "Failed"; m.messageHead = "No speakers found."; m.messageLine1 = "Check that this is on the same Wi-Fi."; m.messageLine2 = "";
    shot(m, out + "/message_fail.ppm");
    m.messageHead = "The speaker refused it."; m.messageLine1 = "Is Apple Music added in the Sonos app?";
    shot(m, out + "/message_long.ppm");
    m.messageTag = "Card"; m.messageHead = "Link not recognised."; m.messageLine1 = "https://example.com/a/very/lon";
    shot(m, out + "/message_link.ppm");
    return 0;
  }
  fprintf(stderr, "usage: host share <link> | ndef <uri or game> | card <hex> | zap <json> | zapsend <game> | game <text> | mister <address> | whole <jpg> <n> <n> | source <uri> <didl> [name [room [icon]]] | taps | menu <n> | modes <mode> ... | knob <n> <steps or p> ... | rooms <n> <x> <y> ... | topo <file> | xml <file> | art <jpg> <ppm> [pieces] | cover <url> <size> | url <url> | ui <dir> [jpg]\n");
  return 2;
}
