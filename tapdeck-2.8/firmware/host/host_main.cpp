// Host harness: builds the hardware-free parts of the firmware on a PC, renders every
// screen to an image and runs the parser checks.   make -C host && host/run_tests.sh
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#include "../tapdeck/art.h"
#include "../tapdeck/boardmark.h"
#include "../tapdeck/gfx.h"
#include "../tapdeck/ndef.h"
#include "../tapdeck/sharelink.h"
#include "../tapdeck/text.h"
#include "../tapdeck/topology.h"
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

int main(int argc, char** argv) {
  std::string cmd = argc > 1 ? argv[1] : "";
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
  if (cmd == "art" && argc > 3) {
    memset(fb, 0, sizeof(fb));
    int rc = drawArt(argv[2], argc > 4 ? pieceRead : fileRead);     // art <jpg> <ppm> pieces
    savePpm(argv[3]);
    printf("rc=%d\n", rc);
    return rc == 0 ? 0 : 1;
  }
  // One screen, for the pictures on the web site (tools/site_images.py):
  //   screen <out.ppm> idle
  //   screen <out.ppm> playing|paused <cover.jpg> <title> <artist> <album> <position s> <duration s>
  if (cmd == "screen" && argc > 3) {
    ui::Model m;
    m.status = ui::ST_OK; m.statusText = "Ready"; m.room = "Living Room"; m.address = "tapdeck.local  192.168.1.57";
    std::string what = argv[3];
    if (what == "idle") { m.screen = ui::IDLE; shot(m, argv[2]); return 0; }
    if (argc < 10) return 2;
    m.screen = ui::PLAYING; m.transport = what == "paused" ? ui::PAUSED : ui::RUNNING;
    m.title = argv[5]; m.artist = argv[6]; m.album = argv[7]; m.position = atoi(argv[8]); m.duration = atoi(argv[9]);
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
  fprintf(stderr, "usage: host share <link> | ndef <uri> | topo <file> | xml <file> | art <jpg> <ppm> [pieces] | ui <dir> [jpg]\n");
  return 2;
}
