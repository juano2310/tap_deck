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
#include "../tapdeck/text.h"
#include "../tapdeck/topology.h"
#include "../tapdeck/track.h"
#include "../tapdeck/ui.h"

static uint16_t fb[gfx::W * gfx::H];

namespace gfx {
void lcdPush(int x, int y, int w, int h, const uint16_t* px) {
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

static bool keepRow(void*, int, int y, int w, int, const uint16_t* px) { return covers::row(y, w, px); }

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
  if (cmd == "ndef" && argc > 2) {
    std::vector<uint8_t> tlv = ndef::buildUriTlv(argv[2]);
    for (uint8_t b : tlv) printf("%02X", b);
    printf("\n");
    size_t off = 0, len = 0;
    std::string uri;
    // pretend page 4.. also has a lock control TLV in front, as NTAG215/216 tags do
    std::vector<uint8_t> mem = {0x01, 0x03, 0xA0, 0x0C, 0x34};
    mem.insert(mem.end(), tlv.begin(), tlv.end());
    int r = ndef::findMessage(mem.data(), mem.size(), off, len);
    bool ok = r == 1 && off + len <= mem.size() && ndef::firstUri(mem.data() + off, len, uri);
    printf("%s\n", ok ? uri.c_str() : "FAIL");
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
    std::string state = "<Event xmlns:r=\"x\"><InstanceID val=\"0\"><TransportState val=\"PLAYING\"/><CurrentPlayMode val=\"NORMAL\"/>"
                        "<CurrentTrack val=\"7\"/><CurrentTrackURI val=\"" + wrapped("x-sonos-http:a&b.mp4", 1) + "\"/><CurrentTrackDuration val=\"0:03:27\"/>"
                        "<CurrentTrackMetaData val=\"" + wrapped(didl("Fast & <Loud>", "The \"Album\"", "/getaa?s=1&u=a"), 1) + "\"/>"
                        "<r:NextTrackURI val=\"x-sonos-http:next.mp4\"/><r:NextTrackMetaData val=\"" + wrapped(didl("Next", "", ""), 1) + "\"/>"
                        "<AVTransportURI val=\"x-rincon-queue:R#0\"/></InstanceID></Event>";
    std::string body = "<e:propertyset xmlns:e=\"y\"><e:property><LastChange>" + wrapped(state, 1) + "</LastChange></e:property></e:propertyset>";
    sonos::EventParser p;
    for (size_t i = 0; i < body.size(); i += 37) p.feed(body.data() + i, body.size() - i < 37 ? body.size() - i : 37);
    sonos::Event e = p.finish();
    printf("%d|%d|%d|%s|%s|%s|%s|%s\n", e.transport, e.track.number, e.track.duration, e.track.title.c_str(), e.track.artist.c_str(),
           e.track.album.c_str(), e.track.artPath.c_str(), e.next.artPath.c_str());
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
    ui::touch(m, true, 40, 300);
    shot(m, out + "/pressed.ppm", jpg);
    ui::touch(m, false, 40, 300);
    m.title.clear(); m.artist.clear();
    shot(m, out + "/noart.ppm");
    m.screen = ui::ROOMS; m.rooms = {"Bedroom", "Kitchen", "Living Room", "Office", "Patio", "Studio"}; m.roomSelected = 2;
    shot(m, out + "/rooms.ppm");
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
  fprintf(stderr, "usage: host share <link> | ndef <uri> | topo <file> | xml <file> | art <jpg> <ppm> [pieces] | cover <url> <size> | url <url> | ui <dir> [jpg]\n");
  return 2;
}
