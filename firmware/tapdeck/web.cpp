// HTTP API used by the app, plus one plain page for setting up Wi-Fi from a browser.
#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>

#include "app.h"
#include "config.h"
#include "sharelink.h"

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
<span class="lab">Album link</span><div class="row"><input id="url" placeholder="Paste a share link" autocapitalize="off"></div>
<div class="acts"><button onclick="act('play')">Play</button><button onclick="act('write')">Write card</button></div>
<script>
const $=i=>document.getElementById(i);const post=(p,b)=>fetch(p,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(b)}).then(r=>r.json());
function say(t){$('st').textContent=t}
function wifi(){post('/api/wifi',{ssid:$('ssid').value,pass:$('pass').value}).then(()=>say('Saved. Restarting and joining the network.'))}
function act(a){post('/api/'+a,{url:$('url').value}).then(r=>say(r.error||(a=='write'?'Hold a blank card on the pad.':'Starting.')))}
function tick(){fetch('/api/status').then(r=>r.json()).then(s=>{$('tag').textContent=s.wifi.ap?'Setup':(s.room.name||'No room');$('dot').className='dot'+(s.wifi.ap?'':' ok');
$('head').textContent=s.wifi.ap?'Join Wi-Fi.':(s.track.title?s.track.title:'Tap a card.');if(!$('st').textContent)say(s.wifi.ap?'Enter your network below.':s.ip)}).catch(()=>{})}
tick();setInterval(tick,3000);
</script></body></html>)HTML";

String js(const std::string& s) {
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
  o += "\"name\":\"" DEVICE_NAME "\",\"version\":\"" FW_VERSION "\",\"host\":\"" HOSTNAME ".local\",";
  o += "\"ip\":" + js(s.ip) + ",";
  o += "\"wifi\":{\"ap\":" + String(s.apMode ? "true" : "false") + ",\"ssid\":" + js(s.ssid) + ",\"rssi\":" + String(WiFi.RSSI()) + "},";
  o += "\"reader\":" + String(s.nfcOk ? "true" : "false") + ",\"speakers\":" + String(s.sonosSeen ? "true" : "false") + ",";
  o += "\"room\":{\"uuid\":" + js(s.roomUuid) + ",\"name\":" + js(s.roomName) + "},";
  static const char* const names[] = {"stopped", "playing", "paused", "loading"};
  o += "\"state\":\"" + String(names[s.transport & 3]) + "\",";
  o += "\"track\":{\"title\":" + js(s.trackValid ? s.track.title : "") + ",\"artist\":" + js(s.trackValid ? s.track.artist : "") +
       ",\"album\":" + js(s.trackValid ? s.track.album : "") + ",\"position\":" + String(s.track.position) + ",\"duration\":" + String(s.track.duration) + "},";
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

void handleWrite() {
  std::string url = arg("url"), what;
  if (!armWrite(url, what)) return sendError(400, "That is not a link the speakers can play.");
  sendJson(200, String("{\"ok\":true,\"what\":") + js(what) + "}");
}

void handleWriteCancel() {
  cancelWrite();
  sendJson(200, "{\"ok\":true}");
}

void handlePlay() {
  sharelink::Item it;
  std::string url = arg("url");
  if (!sharelink::parse(url, it)) return sendError(400, "That is not a link the speakers can play.");
  push(CMD_PLAY_LINK, url);
  sendJson(200, "{\"ok\":true}");
}

void handleTransport() {
  std::string a = arg("action");
  const char* act = a == "play" ? "Play" : a == "pause" ? "Pause" : a == "next" ? "Next" : a == "previous" ? "Previous" : nullptr;
  if (!act) return sendError(400, "action must be play, pause, next or previous.");
  push(CMD_TRANSPORT, act);
  sendJson(200, "{\"ok\":true}");
}

void handleWifi() {
  std::string ssid = arg("ssid");
  if (ssid.empty()) return sendError(400, "ssid is missing.");
  sendJson(200, "{\"ok\":true}");
  delay(300);
  saveWifi(ssid, arg("pass"));
}

void handleNetworks() {
  int n = WiFi.scanNetworks();
  String o = "[";
  for (int i = 0; i < n && i < 20; i++) {
    if (i) o += ",";
    o += "{\"ssid\":" + js(WiFi.SSID(i).c_str()) + ",\"rssi\":" + String(WiFi.RSSI(i)) + "}";
  }
  o += "]";
  WiFi.scanDelete();
  sendJson(200, o);
}

}  // namespace

void webBegin() {
  server.on("/", HTTP_GET, []() { cors(); server.send_P(200, "text/html", PAGE); });
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/rooms", HTTP_GET, handleRooms);
  server.on("/api/room", HTTP_POST, handleRoom);
  server.on("/api/write", HTTP_POST, handleWrite);
  server.on("/api/write", HTTP_DELETE, handleWriteCancel);
  server.on("/api/write/cancel", HTTP_POST, handleWriteCancel);
  server.on("/api/play", HTTP_POST, handlePlay);
  server.on("/api/transport", HTTP_POST, handleTransport);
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
