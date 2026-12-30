// Protocol (the app's side is app/lib/services/deck_ble.dart)
//
//   info     read, open to all     {"name","board","version","proto":1}
//   status   read, paired only     {"board","version","ap","up","ssid","ip","reader","speakers","room"}
//   command  write, paired only    first byte says what:
//              'N'                          list the networks in reach
//              'W' name 00 password         join a network; the device restarts
//              'U' size(4, low first) sha256(32)   start an update
//              'E'                          all sent: check it and restart
//              'X'                          give up the update
//   data     write without reply, paired only   offset(4, low first) then a piece of the firmware
//   event    notify                {"t":"net",...} {"t":"nets"} {"t":"ok","of"[,"max"]} {"t":"err","of","msg"} {"t":"ack","n"}
//
// "max" in the reply to 'U' is the longest value one data write may have on this connection.
// The app may have WINDOW bytes on the way that were not acknowledged yet. They wait in a buffer,
// so writing to flash never holds up the Bluetooth stack.
//
// Bluetooth and Wi-Fi share one radio. The link is quick only while an update is sent (pace());
// a quick link the whole time leaves Wi-Fi too little air, and the speakers stop answering.
#include "ble.h"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <WiFi.h>
#include <freertos/stream_buffer.h>

#include <atomic>

#include "app.h"
#include "config.h"
#include "updater.h"

namespace ble {

namespace {

const char* const SERVICE = "7a9d0001-5d1c-4c8e-9b7a-2f6e54415044";
const char* const INFO = "7a9d0002-5d1c-4c8e-9b7a-2f6e54415044";
const char* const STATUS = "7a9d0003-5d1c-4c8e-9b7a-2f6e54415044";
const char* const COMMAND = "7a9d0004-5d1c-4c8e-9b7a-2f6e54415044";
const char* const DATA = "7a9d0005-5d1c-4c8e-9b7a-2f6e54415044";
const char* const EVENT = "7a9d0006-5d1c-4c8e-9b7a-2f6e54415044";

constexpr size_t WINDOW = 8192;
constexpr size_t ACK_EVERY = 2048;

NimBLECharacteristic* event = nullptr;
QueueHandle_t commands;                       // std::string*
StreamBufferHandle_t incoming = nullptr;      // only while an update runs
std::atomic<uint32_t> expected{0};            // next offset the data must have
std::atomic<bool> lost{false};                // a piece went missing
std::atomic<bool> gone{false};                // the phone disconnected
std::atomic<bool> updating{false};
std::atomic<uint16_t> longest{20};            // bytes in one write on this connection
std::atomic<uint32_t> code{0};                // code on the screen + 1, 0 for none
std::atomic<uint32_t> codeSince{0};

constexpr uint16_t NOBODY = 0xFFFF;
std::atomic<uint16_t> phone{NOBODY};          // handle of the connection
std::atomic<bool> begun{false};

// How often the two sides meet, in units of 1.25 ms, and how long the link survives silence, in
// units of 10 ms: 6 s, more than a search for networks keeps the radio.
void pace(bool quick) {
  uint16_t h = phone;
  if (h == NOBODY) return;
  if (quick) NimBLEDevice::getServer()->updateConnParams(h, 12, 24, 0, 600);    // 15 to 30 ms
  else NimBLEDevice::getServer()->updateConnParams(h, 24, 40, 0, 600);          // 30 to 50 ms
}

void send(const String& json) {
  event->setValue((const uint8_t*)json.c_str(), json.length());
  for (int i = 0; i < 40 && !event->notify(); i++) delay(5);   // out of buffers: wait for some
}
void sendOk(const char* of) { send(String("{\"t\":\"ok\",\"of\":\"") + of + "\"}"); }
void sendError(const char* of, const std::string& text) {
  send(String("{\"t\":\"err\",\"of\":\"") + of + "\",\"msg\":" + app::json(text) + "}");
}

struct ServerEvents : NimBLEServerCallbacks {
  void onConnect(NimBLEServer* server, NimBLEConnInfo& c) override {
    gone = false;
    phone = c.getConnHandle();
    pace(false);
    Serial.printf("[ble] connected\n");
  }
  void onDisconnect(NimBLEServer*, NimBLEConnInfo&, int reason) override {
    gone = true;
    phone = NOBODY;
    code = 0;
    Serial.printf("[ble] disconnected (%d)\n", reason);
  }
  uint32_t onPassKeyDisplay() override {
    uint32_t n = esp_random() % 1000000;
    codeSince = millis();
    code = n + 1;
    return n;
  }
  void onAuthenticationComplete(NimBLEConnInfo& c) override {
    code = 0;
    Serial.printf("[ble] pairing %s\n", c.isAuthenticated() ? "ok" : "failed");
    if (!c.isAuthenticated()) NimBLEDevice::getServer()->disconnect(c.getConnHandle());
  }
} serverEvents;

struct StatusEvents : NimBLECharacteristicCallbacks {
  void onRead(NimBLECharacteristic* c, NimBLEConnInfo&) override {
    String o;
    {
      app::Guard g;
      const app::State& s = app::state;
      auto flag = [](bool b) { return b ? "true" : "false"; };
      o = "{\"board\":\"" BOARD_ID "\",\"version\":\"" FW_VERSION "\",\"ap\":";
      o += flag(s.apMode);
      o += String(",\"up\":") + flag(s.wifiUp) + ",\"ssid\":" + app::json(s.ssid) + ",\"ip\":" + app::json(s.ip);
      o += String(",\"reader\":") + flag(s.nfcOk) + ",\"speakers\":" + flag(s.sonosSeen) + ",\"room\":" + app::json(s.roomName) + "}";
    }
    c->setValue((const uint8_t*)o.c_str(), o.length());
  }
} statusEvents;

struct CommandEvents : NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo& info) override {
    longest = min<int>(512, max<int>(23, info.getMTU()) - 3);
    NimBLEAttValue v = c->getValue();
    if (!v.length()) return;
    std::string* s = new std::string((const char*)v.data(), v.length());
    if (xQueueSend(commands, &s, 0) != pdTRUE) delete s;
  }
} commandEvents;

struct DataEvents : NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* c, NimBLEConnInfo&) override {
    if (!updating || lost) return;
    NimBLEAttValue v = c->getValue();
    const uint8_t* d = v.data();
    size_t n = v.length();
    if (n <= 4) return;
    uint32_t at = d[0] | d[1] << 8 | d[2] << 16 | (uint32_t)d[3] << 24;
    n -= 4;
    if (at != expected || xStreamBufferSend(incoming, d + 4, n, 0) != n) { lost = true; return; }
    expected += n;
  }
} dataEvents;

// 120 ms on each channel, not the 300 ms Arduino takes: the radio is back before the phone gives up.
int scan() { return WiFi.scanNetworks(false, false, false, 120); }

void listNetworks() {
  int n = scan();
  if (n < 0 && WiFi.status() != WL_CONNECTED) {      // it is busy trying to join: pause that for the scan
    WiFi.setAutoReconnect(false);
    WiFi.disconnect();
    delay(200);
    n = scan();
    WiFi.setAutoReconnect(true);
    bool known;
    { app::Guard g; known = !app::state.ssid.empty(); }
    if (known) WiFi.reconnect();
  }
  if (n < 0) return sendError("N", "The network list is not ready. Try again.");
  int sent = 0;
  for (int i = 0; i < n && sent < 20; i++) {
    String name = WiFi.SSID(i);
    bool again = name.isEmpty();
    for (int j = 0; j < i && !again; j++) again = WiFi.SSID(j) == name;     // strongest first: skip its repeats
    if (again) continue;
    send(String("{\"t\":\"net\",\"ssid\":") + app::json(name.c_str()) + ",\"rssi\":" + WiFi.RSSI(i) +
         ",\"lock\":" + (WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "false" : "true") + "}");
    sent++;
  }
  WiFi.scanDelete();
  send("{\"t\":\"nets\"}");
}

void endUpdate() {
  updating = false;
  pace(false);
  vTaskDelay(pdMS_TO_TICKS(50));                // let a write that is under way finish with the buffer
  if (incoming) { vStreamBufferDelete(incoming); incoming = nullptr; }
}

void startUpdate(const std::string& c) {
  if (c.size() != 37) return sendError("U", "Bad request.");
  const uint8_t* p = (const uint8_t*)c.data() + 1;
  uint32_t size = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
  std::string error;
  if (!updater::begin(size, p + 4, error)) return sendError("U", error);
  incoming = xStreamBufferCreate(WINDOW + 1024, 1);
  if (!incoming) { updater::abort(); return sendError("U", "Not enough memory. Restart the Tap Deck and try again."); }
  expected = 0;
  lost = false;
  updating = true;
  pace(true);
  send(String("{\"t\":\"ok\",\"of\":\"U\",\"max\":") + (unsigned)longest + "}");
}

void run(const std::string& c) {
  switch (c[0]) {
    case 'N': listNetworks(); break;
    case 'W': {
      size_t z = c.find('\0');
      if (z == std::string::npos || z < 2 || z > 33) return sendError("W", "The network name is missing.");
      std::string pass = c.substr(z + 1);
      if (!pass.empty() && (pass.size() < 8 || pass.size() > 64)) return sendError("W", "A Wi-Fi password has 8 characters or more.");
      sendOk("W");
      delay(600);
      app::saveWifi(c.substr(1, z - 1), pass);
      break;
    }
    case 'U': startUpdate(c); break;
    case 'X': if (updating) { endUpdate(); updater::abort(); } break;      // not one that runs over Wi-Fi
    default: sendError("?", "This firmware does not know that. Update it.");
  }
}

void task(void*) {
  static uint8_t piece[1024];
  uint32_t acked = 0, lastData = 0;
  bool finishing = false;
  for (;;) {
    std::string* c = nullptr;
    if (xQueueReceive(commands, &c, updating ? 0 : pdMS_TO_TICKS(200)) == pdTRUE) {
      if ((*c)[0] == 'E' && updating) finishing = true;
      else { run(*c); if (updating) { acked = 0; finishing = false; lastData = millis(); } }
      delete c;
    }
    if (code && millis() - codeSince > 60000) code = 0;
    if (!updating) continue;

    std::string error;
    size_t n = xStreamBufferReceive(incoming, piece, sizeof(piece), pdMS_TO_TICKS(20));
    if (n) {
      lastData = millis();
      if (!updater::write(piece, n, error)) { endUpdate(); sendError("U", error); continue; }
      if (updater::received() - acked >= ACK_EVERY) {
        acked = updater::received();
        send(String("{\"t\":\"ack\",\"n\":") + acked + "}");
      }
      continue;
    }
    if (finishing) {
      endUpdate();
      if (!updater::finish(error)) { sendError("E", error); continue; }
      sendOk("E");
      delay(800);
      ESP.restart();
    }
    if (gone || lost || millis() - lastData > 20000) {
      endUpdate();
      updater::abort();
      if (!gone) sendError("U", "Part of the update was lost on the way. Try again, closer to the Tap Deck.");
    }
  }
}

}  // namespace

void begin() {
  commands = xQueueCreate(4, sizeof(std::string*));
  NimBLEDevice::init(DEVICE_NAME);
  NimBLEDevice::setMTU(515);                                        // values of 512 bytes, the most there is
  NimBLEDevice::setSecurityAuth(true, true, true);                  // remember the phone, ask for the code, secure connections
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);

  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(&serverEvents, false);
  server->advertiseOnDisconnect(true);
  NimBLEService* s = server->createService(SERVICE);
  const uint32_t paired = NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN;
  NimBLECharacteristic* info = s->createCharacteristic(INFO, NIMBLE_PROPERTY::READ);
  info->setValue("{\"name\":\"" DEVICE_NAME "\",\"board\":\"" BOARD_ID "\",\"version\":\"" FW_VERSION "\",\"proto\":1}");
  s->createCharacteristic(STATUS, NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC | NIMBLE_PROPERTY::READ_AUTHEN, 512)
      ->setCallbacks(&statusEvents);
  s->createCharacteristic(COMMAND, NIMBLE_PROPERTY::WRITE | paired, 200)->setCallbacks(&commandEvents);
  s->createCharacteristic(DATA, NIMBLE_PROPERTY::WRITE_NR | paired, 512)->setCallbacks(&dataEvents);
  event = s->createCharacteristic(EVENT, NIMBLE_PROPERTY::NOTIFY, 256);

  NimBLEAdvertising* a = NimBLEDevice::getAdvertising();
  a->addServiceUUID(SERVICE);
  a->enableScanResponse(true);
  a->setName(DEVICE_NAME);
  xTaskCreatePinnedToCore(task, "ble", 7 * 1024, nullptr, 1, nullptr, 0);
  a->start();
  begun = true;
  Serial.printf("[ble] on, %u free memory\n", (unsigned)ESP.getFreeHeap());
}

bool connected() { return phone != NOBODY; }

void quiet(bool on) {
  if (!begun || connected()) return;           // after a phone has left it can be found again by itself
  NimBLEAdvertising* a = NimBLEDevice::getAdvertising();
  if (on) a->stop();
  else if (!a->isAdvertising()) a->start();
}

std::string pairingCode() {
  uint32_t c = code;
  if (!c) return "";
  char b[12];
  snprintf(b, sizeof(b), "%03u %03u", (unsigned)((c - 1) / 1000), (unsigned)((c - 1) % 1000));
  return b;
}

}  // namespace ble
