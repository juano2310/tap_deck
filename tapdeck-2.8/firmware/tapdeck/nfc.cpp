#include "nfc.h"

#include <Arduino.h>
#include <Wire.h>

#include <vector>

#include "config.h"
#include "ndef.h"

namespace nfc {

namespace {

TwoWire& bus = Wire1;
bool started = false;

// The reader and the volume knob share this bus and are used by different tasks. Held while a
// request is sent and its answer is read out of Wire1's buffer.
SemaphoreHandle_t busMutex = xSemaphoreCreateMutex();
struct Lock {
  Lock() { xSemaphoreTake(busMutex, portMAX_DELAY); }
  ~Lock() { xSemaphoreGive(busMutex); }
};
uint8_t sak = 0xFF;
uint8_t card[10], cardLen = 0;      // the one present() found
int chances = 0;                    // how often it may still be selected again
enum Reach : int8_t { UNSET = -1, NEAR, FAR };
Reach reach = UNSET;                // what the reader is set to

bool ready(uint16_t timeoutMs) {
  uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    {
      Lock lock;
      if (bus.requestFrom((uint8_t)NFC_ADDR, (uint8_t)1) == 1 && (bus.read() & 1)) return true;
    }
    delay(4);
  }
  return false;
}

// Sends a PN532 command and returns the reply data (after the command echo). -1 on failure.
int exchange(const uint8_t* cmd, uint8_t n, uint8_t* reply, uint8_t cap, uint16_t timeoutMs) {
  uint8_t frame[48];
  if (n + 9 > (int)sizeof(frame)) return -1;
  uint8_t len = n + 1, sum = 0xD4, i = 0;
  frame[i++] = 0x00; frame[i++] = 0x00; frame[i++] = 0xFF;
  frame[i++] = len; frame[i++] = (uint8_t)(~len + 1); frame[i++] = 0xD4;
  for (uint8_t k = 0; k < n; k++) { frame[i++] = cmd[k]; sum += cmd[k]; }
  frame[i++] = (uint8_t)(~sum + 1);
  frame[i++] = 0x00;
  {
    Lock lock;
    bus.beginTransmission((uint8_t)NFC_ADDR);
    bus.write(frame, i);
    if (bus.endTransmission() != 0) return -1;
  }

  if (!ready(60)) return -1;                                   // ACK frame
  uint8_t ack[7];
  {
    Lock lock;
    if (bus.requestFrom((uint8_t)NFC_ADDR, (uint8_t)7) != 7) return -1;
    for (auto& b : ack) b = bus.read();
  }
  if (!(ack[1] == 0x00 && ack[2] == 0x00 && ack[3] == 0xFF && ack[4] == 0x00 && ack[5] == 0xFF)) return -1;

  if (!ready(timeoutMs)) return -1;
  uint8_t want = cap + 9;                                      // status, 00 00 FF, len, lcs, D5, cmd+1, data, dcs, 00
  if (want > 60) want = 60;
  uint8_t got, raw[60];
  {
    Lock lock;
    got = bus.requestFrom((uint8_t)NFC_ADDR, want);
    for (uint8_t k = 0; k < got; k++) raw[k] = bus.read();
  }
  if (got < 9 || raw[1] != 0x00 || raw[2] != 0x00 || raw[3] != 0xFF) return -1;
  uint8_t l = raw[4];
  if ((uint8_t)(l + raw[5]) != 0 || l < 2 || raw[6] != 0xD5 || raw[7] != (uint8_t)(cmd[0] + 1)) return -1;
  int dataLen = l - 2;
  if (dataLen > cap || 8 + dataLen > got) return -1;
  memcpy(reply, raw + 8, dataLen);
  return dataLen;
}

const int CHANCES = 6;

// FAR is how the chip comes (UM0701-02, table 19): full power, for a card held in front of the plate.
// A card that lies on the plate is only some 6 mm from the antenna, and that is too much for it: one
// was seen in 0 of 40 looks. With less power (the third value) and less gain (the first) it was seen
// in every look, at half the power and at a quarter. NEAR is between those two.
void setReach(Reach to) {
  if (to == reach) return;
  const bool near = to == NEAR;
  const uint8_t analog[] = {0x32, 0x0A, (uint8_t)(near ? 0x49 : 0x59), 0xF4, (uint8_t)(near ? 0x18 : 0x3F), 0x11, 0x4D, 0x85, 0x61, 0x6F, 0x26, 0x62, 0x87};
  uint8_t r[4];
  if (exchange(analog, sizeof(analog), r, sizeof(r), 100) >= 0) reach = to;
}

void changeReach() { setReach(reach == NEAR ? FAR : NEAR); }

// Looks for a card. `fresh`: the field is off for a moment before. A card that was slid into it can
// have got too little power to start properly, and may then stay silent until it has had none at all.
bool select(bool fresh, uint8_t* uid, uint8_t& uidLen) {
  const uint8_t off[] = {0x32, 0x01, 0x00}, on[] = {0x32, 0x01, 0x01};
  const uint8_t list[] = {0x4A, 0x01, 0x00};                   // one ISO 14443-A target
  uint8_t r[24];
  if (fresh) {
    exchange(off, sizeof(off), r, sizeof(r), 100);
    delay(8);
    exchange(on, sizeof(on), r, sizeof(r), 100);
    delay(6);                                                  // a card may take 5 ms to start
  }
  int n = exchange(list, sizeof(list), r, sizeof(r), 400);
  if (n < 6 || r[0] != 1) return false;
  if (r[5] > 10 || 6 + r[5] > n) return false;
  sak = r[4];
  uidLen = r[5];
  memcpy(uid, r + 6, uidLen);
  return true;
}

// After an answer that was lost a card does not listen until it is selected again. Half of the
// chances are taken with the other reach.
bool selectAgain() {
  while (chances > 0) {
    if (--chances % 2 == 0) changeReach();
    uint8_t uid[10], n = 0;
    if (select(true, uid, n)) return n == cardLen && memcmp(uid, card, n) == 0;
  }
  return false;
}

bool tagCommandOnce(const uint8_t* tx, uint8_t n, uint8_t* rx, uint8_t rxCap, int& rxLen) {
  uint8_t cmd[24] = {0x40, 0x01};                              // InDataExchange with target 1
  if (n + 2 > (int)sizeof(cmd)) return false;
  memcpy(cmd + 2, tx, n);
  uint8_t reply[24];
  int r = exchange(cmd, n + 2, reply, sizeof(reply), 300);
  if (r < 1 || reply[0] != 0x00) return false;
  rxLen = r - 1;
  if (rxLen > rxCap) rxLen = rxCap;
  memcpy(rx, reply + 1, rxLen);
  return true;
}

// Reading a page or writing it does no harm when it is done twice.
bool tagCommand(const uint8_t* tx, uint8_t n, uint8_t* rx, uint8_t rxCap, int& rxLen) {
  do {
    if (tagCommandOnce(tx, n, rx, rxCap, rxLen)) return true;
  } while (selectAgain());
  return false;
}

bool readPages(uint8_t page, uint8_t* out16) {                 // NTAG READ: four pages at once
  uint8_t tx[2] = {0x30, page};
  int n = 0;
  return tagCommand(tx, 2, out16, 16, n) && n == 16;
}

bool writePage(uint8_t page, const uint8_t* d) {
  uint8_t tx[6] = {0xA2, page, d[0], d[1], d[2], d[3]};
  uint8_t rx[4];
  int n = 0;
  return tagCommand(tx, 6, rx, sizeof(rx), n);
}

}  // namespace

bool begin() {
  {
    Lock lock;
    if (!started) {
      started = bus.begin(PIN_NFC_SDA, PIN_NFC_SCL, 100000);
      // A restart in the middle of a transfer can leave the reader holding the bus until its power is
      // taken off. So every restart waits for the end of the transfer, and no other one starts.
      if (started) esp_register_shutdown_handler([]() { xSemaphoreTake(busMutex, pdMS_TO_TICKS(200)); });
    }
    bus.setTimeOut(60);
  }
  delay(20);
  uint8_t reply[8];
  for (int attempt = 0; attempt < 4; attempt++) {
    const uint8_t version[] = {0x02};
    if (exchange(version, 1, reply, sizeof(reply), 200) >= 4 && reply[0] == 0x32) {
      const uint8_t sam[] = {0x14, 0x01, 0x14, 0x01};          // normal mode
      exchange(sam, sizeof(sam), reply, sizeof(reply), 200);
      const uint8_t retries[] = {0x32, 0x05, 0xFF, 0x01, 0x02}; // give up quickly when no card is there
      exchange(retries, sizeof(retries), reply, sizeof(reply), 200);
      reach = UNSET;
      setReach(NEAR);
      return true;
    }
    delay(100);
  }
  return false;
}

bool present(uint8_t* uid, uint8_t& uidLen) {
  // A card that is there keeps its power: a phone would come up with another number each time.
  static bool found = false;
  chances = CHANCES;
  found = select(!found, uid, uidLen);
  if (!found) { changeReach(); return false; }                 // the next look is with the other reach
  cardLen = uidLen;
  memcpy(card, uid, uidLen);
  return true;
}

std::string effort() {
  return "selected again " + std::to_string(CHANCES - chances) + "x, " + (reach == NEAR ? "near" : "far");
}

Result readCard(ndef::Kind& kind, std::string& text) {
  kind = ndef::NOTHING;
  if (sak != 0x00) return NOT_SUPPORTED;                       // not an NTAG / Ultralight family card
  std::vector<uint8_t> mem;
  uint8_t block[16];
  if (!readPages(3, block)) return FAILED;                     // page 3 = capability container, then pages 4..6
  if (block[0] != 0xE1) return EMPTY;
  int capacity = block[2] * 8;
  mem.insert(mem.end(), block + 4, block + 16);
  size_t off = 0, len = 0;
  for (;;) {
    int found = ndef::findMessage(mem.data(), mem.size(), off, len);
    if (found == 1 && off + len <= mem.size()) break;
    if (found == 0 && mem.size() >= 16) {
      // no message TLV in what was read; a TLV header always fits in the first pages
      bool terminated = false;
      for (uint8_t b : mem) if (b == 0xFE) { terminated = true; break; }
      if (terminated || mem.size() >= 32) return EMPTY;
    }
    if ((int)mem.size() >= capacity || mem.size() > 900) return EMPTY;
    uint8_t page = (uint8_t)(4 + mem.size() / 4);
    if (!readPages(page, block)) return FAILED;
    mem.insert(mem.end(), block, block + 16);
  }
  kind = ndef::content(mem.data() + off, len, text);
  return kind != ndef::NOTHING ? OK : EMPTY;
}

Result writeCard(bool game, const std::string& text, int& used, int& capacity) {
  used = capacity = 0;
  if (sak != 0x00) return NOT_SUPPORTED;
  uint8_t block[16];
  if (!readPages(3, block)) return FAILED;
  if (block[0] != 0xE1) return NOT_SUPPORTED;                  // not NDEF formatted
  capacity = block[2] * 8;
  std::vector<uint8_t> tlv = game ? ndef::buildTextTlv(text) : ndef::buildUriTlv(text);
  used = (int)tlv.size();
  if (used > capacity) return TOO_SMALL;
  for (size_t i = 0; i < tlv.size(); i += 4) {
    if (!writePage((uint8_t)(4 + i / 4), tlv.data() + i)) return FAILED;
  }
  std::string check;
  ndef::Kind kind;
  // the tag has to be selected again before it is read back
  uint8_t uid[10], uidLen = 0;
  if (!present(uid, uidLen)) return FAILED;
  return (readCard(kind, check) == OK && check == text) ? OK : FAILED;
}

bool busWrite(uint8_t address, const uint8_t* data, uint8_t n) {
  Lock lock;
  if (!started) return false;
  bus.beginTransmission(address);
  bus.write(data, n);
  return bus.endTransmission() == 0;
}

bool busRead(uint8_t address, uint8_t* data, uint8_t n) {
  Lock lock;
  if (!started) return false;
  if (bus.requestFrom(address, n) != n) return false;
  for (uint8_t i = 0; i < n; i++) data[i] = bus.read();
  return true;
}

}  // namespace nfc
