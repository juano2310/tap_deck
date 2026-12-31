// HTTP API used by the app, plus one plain page for setting up Wi-Fi from a browser.
#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "app.h"
#include "config.h"
#include "radio.h"
#include "sharelink.h"
#include "updater.h"
#include "zapmsg.h"

namespace app {

namespace {

WebServer server(80);
DNSServer dns;
bool dnsOn = false;

const char PAGE[] PROGMEM = R"HTML(<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Tap Deck</title><style>
body{margin:0;background:#0a0a09;color:#f2f1ec;font:15px/1.45 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif}
*{box-sizing:border-box;border-radius:0}.bar{height:52px;display:flex;align-items:center;justify-content:space-between;padding:0 24px;border-bottom:1px solid #2a2a27}
.wm{font-weight:700;letter-spacing:3.2px;text-transform:uppercase}.lab,button{font:500 11px/1.3 ui-monospace,Menlo,Consolas,monospace;letter-spacing:1.6px;text-transform:uppercase}
.lab{display:block;color:#8e8d86;padding:32px 24px 10px;border-bottom:1px solid #2a2a27}h1{font-weight:500;font-size:40px;line-height:1.02;letter-spacing:-1.2px;margin:32px 24px}
.row{padding:18px 24px;border-bottom:1px solid #2a2a27}input{display:block;width:100%;padding:0 0 12px;border:0;border-bottom:1px solid #2a2a27;background:transparent;color:#f2f1ec;font:20px/1.5 ui-monospace,Menlo,Consolas,monospace}
input:focus{outline:0;border-bottom-color:#f2f1ec}input::placeholder{color:#7d7c75}.acts{display:flex;gap:12px;padding:18px 24px}
button{flex:1;height:48px;border:1px solid #f2f1ec;background:transparent;color:#f2f1ec;cursor:pointer}button.f{background:#f2f1ec;color:#0a0a09}
#st{color:#8e8d86}.dot{display:inline-block;width:6px;height:6px;border-radius:50%;background:#8e8d86;margin-right:8px}.ok{background:#57a6ff}
</style></head><body><div class="bar"><span class="wm">Tap Deck</span><span class="lab" style="padding:0;border:0;color:#f2f1ec"><i id="dot" class="dot"></i><span id="tag">...</span></span></div>
<h1 id="head">Tap Deck.</h1><div class="row" id="st"></div>
<span class="lab">Wi-Fi</span><div class="row"><input id="ssid" placeholder="Network name" autocapitalize="off"></div><div class="row"><input id="pass" type="password" placeholder="Password"></div>
<div class="acts"><button class="f" onclick="wifi()">Join</button></div>
<span class="lab" id="what">Album link</span><div class="row"><input id="url" placeholder="Paste a share link" autocapitalize="off"></div>
<div class="acts"><button onclick="act('play')">Play</button><button onclick="act('write')">Write card</button></div>
<span class="lab">Brightness</span><div class="acts" id="level"><button onclick="bright('high')">High</button><button onclick="bright('medium')">Medium</button><button onclick="bright('low')">Low</button><button onclick="bright('night')">Night</button></div>
<span class="lab">Use for</span><div class="row"><input id="mister" placeholder="MiSTer address, for games" autocapitalize="off" autocorrect="off"></div>
<div class="acts" id="use"><button onclick="use('music')">Music</button><button onclick="use('games')">Games</button><button onclick="use('both')">Both</button></div>
<span class="lab">Firmware</span><div class="row" id="fw">...</div>
<div class="acts"><button id="up" onclick="latest()">Update</button><button onclick="$('file').click()">From a file</button><input id="file" type="file" accept=".bin" style="display:none" onchange="if(this.files[0])flash(this.files[0])"></div>
<script>
const $=i=>document.getElementById(i);const post=(p,b)=>fetch(p,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(b)}).then(r=>r.json());
function say(t){$('st').textContent=t}
function wifi(){post('/api/wifi',{ssid:$('ssid').value,pass:$('pass').value}).then(()=>say('Saved. Restarting and joining the network.'))}
function use(u){post('/api/games',{use:u,mister:$('mister').value.trim()}).then(r=>say(r.error||'Saved. Restarting.'))}
const lit=l=>[...$('level').children].forEach(b=>b.className=b.textContent.toLowerCase()==l?'f':'');
function bright(l){post('/api/brightness',{level:l}).then(r=>r.error?say(r.error):lit(l))}
function act(a){post('/api/'+a,{url:$('url').value}).then(r=>say(r.error||(a=='write'?'Hold a blank card on the pad.':'Starting.')))}
const FEED=")HTML" FIRMWARE_FEED R"HTML(";let board='',busy=false,shown=-1;
function flash(blob){if(busy)return;busy=true;const x=new XMLHttpRequest();x.open('POST','/api/update');x.setRequestHeader('X-Tap-Deck','1');x.setRequestHeader('Content-Type','application/octet-stream');
x.upload.onprogress=e=>$('fw').textContent='Updating '+Math.round(100*e.loaded/e.total)+' %. Do not unplug it.';
x.onload=()=>{let e='';try{e=JSON.parse(x.response).error||''}catch(_){}busy=!e;$('fw').textContent=e||'Updated. The Tap Deck is restarting.';if(!e)setTimeout(()=>location.reload(),15000)};
x.onerror=()=>{busy=false;$('fw').textContent='The connection was lost. Try again.'};x.send(blob)}
async function latest(){if(busy)return;$('fw').textContent='Downloading.';try{const m=await(await fetch(FEED+'manifest.json',{cache:'no-store'})).json(),f=m.boards[board].app;const r=await fetch(FEED+f.file);if(!r.ok)throw 0;flash(await r.blob())}catch(_){$('fw').textContent='The new version could not be downloaded. Is this phone or computer online?'}}
function tick(){if(busy)return;fetch('/api/status').then(r=>r.json()).then(s=>{if(!board){board=s.board;$('fw').textContent='Version '+s.version;fetch(FEED+'manifest.json',{cache:'no-store'}).then(r=>r.json()).then(m=>{if(!busy)$('fw').textContent=m.version==s.version?'Version '+s.version+', the latest.':'Version '+s.version+'. Version '+m.version+' is available.'}).catch(()=>{})}
$('tag').textContent=s.wifi.ap?'Setup':(s.room.name||'No room');$('dot').className='dot'+(s.wifi.ap?'':' ok');lit(s.brightness);
const n=['music','games','both'].indexOf(s.use);if(shown!=n){shown=n;$('mister').value=s.mister.address;[...$('use').children].forEach((b,i)=>b.className=i==n?'f':'');
if(n){$('what').textContent=n==1?'Game':'Album link or game';$('url').placeholder=n==1?'@System/Title':'Share link, or @System/Title'}}
$('head').textContent=s.wifi.ap?'Join Wi-Fi.':(s.game.title||s.track.title||'Place a card.');if(!$('st').textContent)say(s.wifi.ap?'Enter your network below.':s.ip)}).catch(()=>{})}
tick();setInterval(tick,3000);
</script></body></html>)HTML";

}  // namespace

String json(const std::string& s) {
  String o = "\"";
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
    else if (c == '\n') o += "\\n";
    else if (c < 0x20) o += ' ';
    else o += (char)c;
  }
  o += "\"";
  return o;
}

namespace {

String js(const std::string& s) { return json(s); }

const char* const levels[] = {"high", "medium", "low", "night"};      // in the order of Brightness

void cors() {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.sendHeader("Access-Control-Allow-Private-Network", "true");
  server.sendHeader("Cache-Control", "no-store");
}

void sendJson(int code, const String& body) {
  cors();
  server.send(code, "application/json", body);
}

void sendError(int code, const char* text) { sendJson(code, String("{\"error\":") + js(text) + "}"); }

std::string arg(const char* name) { return std::string(server.arg(name).c_str()); }

void handleStatus() {
  String o = "{";
  {
  Guard g;
  const State& s = state;
  state.statusAt = millis() | 1;
  o += "\"name\":\"" DEVICE_NAME "\",\"version\":\"" FW_VERSION "\",\"board\":\"" BOARD_ID "\",\"host\":\"" HOSTNAME ".local\",";
  o += "\"ip\":" + js(s.ip) + ",";
  o += "\"wifi\":{\"ap\":" + String(s.apMode ? "true" : "false") + ",\"ssid\":" + js(s.ssid) + ",\"rssi\":" + String(WiFi.RSSI()) + "},";
  o += "\"reader\":" + String(s.nfcOk ? "true" : "false") + ",\"knob\":" + String(s.knobOk ? "true" : "false") + ",\"speakers\":" + String(s.sonosSeen ? "true" : "false") + ",";
  o += "\"room\":{\"uuid\":" + js(s.roomUuid) + ",\"name\":" + js(s.roomName) + "},";
  static const char* const names[] = {"stopped", "playing", "paused", "loading"};
  o += "\"state\":\"" + String(names[s.transport & 3]) + "\",";
  const sonos::Track& t = shownTrack();
  o += "\"track\":{\"title\":" + js(s.trackValid ? t.title : "") + ",\"artist\":" + js(s.trackValid ? t.artist : "") +
       ",\"album\":" + js(s.trackValid ? t.album : "") + ",\"position\":" + String(t.position) + ",\"duration\":" + String(t.duration) + "},";
  o += "\"cover\":{\"from\":" + js(s.coverFrom) + ",\"http\":" + String(s.coverHttp) + ",\"decode\":" + String(s.coverDecode) +
       ",\"ms\":" + String(s.coverMs) + "},";
  o += "\"memory\":{\"free\":" + String((unsigned)ESP.getFreeHeap()) + ",\"low\":" + String((unsigned)ESP.getMinFreeHeap()) +
       ",\"block\":" + String((unsigned)ESP.getMaxAllocHeap()) + "},";
  o += "\"radio\":{\"power\":" + String(radio::correction()) + ",\"calibration\":" + String(radio::calibration()) + "},";
  o += "\"shuffle\":" + String(s.shuffle ? "true" : "false") + ",";
  o += "\"volume\":" + String(s.use == USE_GAMES ? -1 : s.roomVolume) + ",";
  o += "\"brightness\":\"" + String(levels[s.brightness]) + "\",";
  static const char* const uses[] = {"music", "games", "both"};
  o += "\"use\":\"" + String(uses[s.use]) + "\",\"mister\":{\"address\":" + js(s.mister) + ",\"connected\":" + String(s.misterSeen ? "true" : "false") + "},";
  o += "\"game\":{\"running\":" + String(s.gameOn ? "true" : "false") + ",\"title\":" + js(s.gameOn ? s.gameTitle : "") +
       ",\"system\":" + js(s.gameOn ? s.gameSystem : "") + ",\"front\":" + String(s.gameFront ? "true" : "false") + "},";
  o += "\"card\":{\"present\":" + String(s.cardPresent ? "true" : "false") + ",\"uid\":" + js(s.cardUid) + ",\"link\":" + js(s.cardLink) + "},";
  o += "\"write\":{\"state\":" + js(s.writeState) + ",\"message\":" + js(s.writeMessage) + ",\"link\":" + js(s.writeLink) + "}}";
  }
  sendJson(200, o);
}

void handleRooms() {
  String o = "[";
  {
    Guard g;
    for (size_t i = 0; i < state.rooms.size(); i++) {
      const sonos::Room& r = state.rooms[i];
      if (i) o += ",";
      o += "{\"uuid\":" + js(r.uuid) + ",\"name\":" + js(r.name) + ",\"selected\":" + String(r.uuid == state.roomUuid ? "true" : "false") + "}";
    }
  }
  o += "]";
  push(CMD_REFRESH_ROOMS);
  sendJson(200, o);
}

void handleRoom() {
  std::string uuid = arg("uuid");
  if (uuid.empty()) return sendError(400, "uuid is missing.");
  selectRoom(uuid);
  sendJson(200, "{\"ok\":true}");
}

Use used() { Guard g; return state.use; }

const char* notPlayable() {
  return used() == USE_MUSIC ? "That is not a link the speakers can play." : "That is neither a music link nor a game, like @SNES/Title.";
}

void handleWrite() {
  std::string url = arg("url"), what;
  if (!armWrite(url, what)) return sendError(400, notPlayable());
  sendJson(200, String("{\"ok\":true,\"what\":") + js(what) + "}");
}

void handleWriteCancel() {
  cancelWrite();
  sendJson(200, "{\"ok\":true}");
}

void handlePlay() {
  sharelink::Item it;
  std::string url = arg("url");
  if (sharelink::parse(url, it)) {
    if (used() == USE_GAMES) return sendError(409, "Music is off in the settings.");
    { Guard g; state.gameFront = false; }
    push(CMD_PLAY_LINK, url);
  } else if (used() != USE_MUSIC && zapmsg::isGame(url)) {
    startGame(url);
  } else {
    return sendError(400, notPlayable());
  }
  sendJson(200, "{\"ok\":true}");
}

void handleTransport() {
  std::string a = arg("action");
  const char* act = a == "play" ? "Play" : a == "pause" ? "Pause" : a == "next" ? "Next" : a == "previous" ? "Previous" : nullptr;
  if (!act) return sendError(400, "action must be play, pause, next or previous.");
  if (a == "next" || a == "previous") skip(a == "next" ? 1 : -1);
  else push(CMD_TRANSPORT, act);
  sendJson(200, "{\"ok\":true}");
}

void handleGame() {
  if (arg("action") != "stop") return sendError(400, "action must be stop.");
  if (used() == USE_MUSIC) return sendError(409, "Games are off in the settings.");
  stopGame();
  sendJson(200, "{\"ok\":true}");
}

// While a game and music run at once: which of them the screen shows.
void handleShow() {
  std::string what = arg("what");
  if (what != "game" && what != "music") return sendError(400, "what must be game or music.");
  bool on;
  {
    Guard g;
    on = state.gameOn;
    if (on) state.gameFront = what == "game";
  }
  if (!on) return sendError(409, "No game runs.");
  sendJson(200, "{\"ok\":true}");
}

void handleVolume() {
  std::string level = arg("level");
  int v = level.empty() || level.size() > 3 || level.find_first_not_of("0123456789") != std::string::npos ? -1 : atoi(level.c_str());
  if (v < 0 || v > 100) return sendError(400, "level must be a number from 0 to 100.");
  if (used() == USE_GAMES) return sendError(409, "Music is off in the settings.");
  if (!setVolume(v)) return sendError(409, "Choose a room first.");
  sendJson(200, "{\"ok\":true}");
}

void handleShuffle() {
  std::string to = arg("state");
  if (to != "on" && to != "off") return sendError(400, "state must be on or off.");
  if (used() == USE_GAMES) return sendError(409, "Music is off in the settings.");
  if (!setShuffle(to == "on")) return sendError(409, "Choose a room first.");
  sendJson(200, "{\"ok\":true}");
}

void handleBrightness() {
  std::string level = arg("level");
  for (int i = 0; i < 4; i++) {
    if (level != levels[i]) continue;
    setBrightness((Brightness)i);
    return sendJson(200, "{\"ok\":true}");
  }
  sendError(400, "level must be high, medium, low or night.");
}

// What the device is for, and where the MiSTer is. Without `mister` the address stays as it is.
void handleGames() {
  std::string how = arg("use"), mister = arg("mister"), host;
  uint16_t port;
  if (!server.hasArg("mister")) { Guard g; mister = state.mister; }
  if (how != "music" && how != "games" && how != "both") return sendError(400, "use must be music, games or both.");
  bool good = zapmsg::address(mister, host, port);
  if (!good && (how != "music" || !mister.empty())) return sendError(400, "Enter the MiSTer's address, like mister.local or 192.168.1.60.");
  sendJson(200, "{\"ok\":true}");
  delay(300);
  saveUse(how == "games" ? USE_GAMES : how == "both" ? USE_BOTH : USE_MUSIC, mister);
}

void handleWifi() {
  std::string ssid = arg("ssid");
  if (ssid.empty()) return sendError(400, "ssid is missing.");
  sendJson(200, "{\"ok\":true}");
  delay(300);
  saveWifi(ssid, arg("pass"));
}

void handleNetworks() {
  int n = WiFi.scanNetworks(false, false, false, 120);     // 120 ms a channel: the screen stands still meanwhile
  String o = "[";
  for (int i = 0; i < n && i < 20; i++) {
    if (i) o += ",";
    o += "{\"ssid\":" + js(WiFi.SSID(i).c_str()) + ",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
  }
  o += "]";
  WiFi.scanDelete();
  sendJson(200, o);
}

// Firmware update. The image is the plain request body. The X-Tap-Deck header keeps other web sites
// out: a browser only lets this device's own page send it, as it is not in the list cors() gives.
std::string updateError;

bool fromHex(const String& s, uint8_t* out) {
  if (s.length() != 64) return false;
  for (int i = 0; i < 32; i++) {
    char b[3] = {s[2 * i], s[2 * i + 1], 0}, *end;
    out[i] = (uint8_t)strtoul(b, &end, 16);
    if (*end) return false;
  }
  return true;
}

void handleUpdateBody() {
  HTTPRaw& r = server.raw();
  static bool mine = false;
  static int shown = -1;
  if (r.status == RAW_START) {
    mine = false;
    shown = -1;
    uint8_t sum[32];
    bool have = fromHex(server.header("X-Sha256"), sum);
    updateError.clear();
    if (!server.hasHeader("X-Tap-Deck")) { updateError = "Use the Tap Deck app or this page."; return; }
    mine = updater::begin(server.clientContentLength(), have ? sum : nullptr, updateError);
    if (mine) drawNow();
  } else if (r.status == RAW_WRITE) {
    if (mine && !updater::write(r.buf, r.currentSize, updateError)) mine = false;
    if (updater::percent() != shown) { shown = updater::percent(); drawNow(); }
  } else if (r.status == RAW_END) {
    if (mine) updater::finish(updateError);
    mine = false;
  } else if (mine) {
    updater::abort();
    mine = false;
  }
}

void handleUpdate() {
  if (!updateError.empty()) return sendError(400, updateError.c_str());
  sendJson(200, "{\"ok\":true}");
  delay(500);
  ESP.restart();
}

}  // namespace

void webBegin() {
  static const char* wanted[] = {"X-Tap-Deck", "X-Sha256"};
  server.collectHeaders(wanted, 2);
  server.on("/api/update", HTTP_POST, handleUpdate, handleUpdateBody);
  server.on("/", HTTP_GET, []() { cors(); server.send_P(200, "text/html", PAGE); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/rooms", HTTP_GET, handleRooms);
  server.on("/api/room", HTTP_POST, handleRoom);
  server.on("/api/write", HTTP_POST, handleWrite);
  server.on("/api/write", HTTP_DELETE, handleWriteCancel);
  server.on("/api/write/cancel", HTTP_POST, handleWriteCancel);
  server.on("/api/play", HTTP_POST, handlePlay);
  server.on("/api/transport", HTTP_POST, handleTransport);
  server.on("/api/game", HTTP_POST, handleGame);
  server.on("/api/games", HTTP_POST, handleGames);
  server.on("/api/show", HTTP_POST, handleShow);
  server.on("/api/volume", HTTP_POST, handleVolume);
  server.on("/api/shuffle", HTTP_POST, handleShuffle);
  server.on("/api/brightness", HTTP_POST, handleBrightness);
  server.on("/api/wifi", HTTP_POST, handleWifi);
  server.on("/api/networks", HTTP_GET, handleNetworks);
  server.onNotFound([]() {
    if (server.method() == HTTP_OPTIONS) { cors(); server.send(204); return; }
    bool ap;
    { Guard g; ap = state.apMode; }
    if (ap) {            // captive portal: every other address lands on the setup page
      server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/");
      server.send(302, "text/plain", "");
      return;
    }
    sendError(404, "Not found.");
  });
  server.begin();
}

void webLoop() {
  bool ap;
  { Guard g; ap = state.apMode; }
  if (ap && !dnsOn) { dns.start(53, "*", WiFi.softAPIP()); dnsOn = true; }
  if (!ap && dnsOn) { dns.stop(); dnsOn = false; }
  if (dnsOn) dns.processNextRequest();
  server.handleClient();
}

}  // namespace app
