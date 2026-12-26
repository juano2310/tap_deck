#include "updater.h"

#include <Arduino.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/sha256.h>

#include <atomic>

#include "boardmark.h"
#include "config.h"

// Called by the Arduino core at start: do not accept a new version yet, see confirmRunning().
bool verifyRollbackLater() { return true; }

namespace updater {

namespace {

// Every firmware file carries this text, so a file for another board can be told apart.
const char MARK[] = "TAPDECK-BOARD=" BOARD_ID ";";
MarkFinder finder(MARK);
mbedtls_sha256_context sha;
uint8_t want[32];
bool haveSha = false;
uint32_t total = 0;
std::atomic<uint32_t> got{0};
std::atomic<bool> running{false};

bool fail(std::string& error, const char* text) {
  error = text;
  Serial.printf("[update] %s (%s)\n", text, Update.errorString());
  abort();
  return false;
}

}  // namespace

bool begin(uint32_t size, const uint8_t* sha256, std::string& error) {
  bool idle = false;
  if (!running.compare_exchange_strong(idle, true)) { error = "An update is already running."; return false; }
  got = 0;
  total = size;
  haveSha = sha256 != nullptr;
  if (haveSha) memcpy(want, sha256, 32);
  finder.reset();
  mbedtls_sha256_init(&sha);
  mbedtls_sha256_starts(&sha, 0);
  if (size < 100000) return fail(error, "That is not a Tap Deck firmware file.");
  if (!Update.begin(size)) return fail(error, "The file is too big for this board.");
  Serial.printf("[update] %u bytes, %u free memory\n", (unsigned)size, (unsigned)ESP.getFreeHeap());
  return true;
}

bool write(const uint8_t* data, size_t n, std::string& error) {
  if (!running) { error = "No update is running."; return false; }
  if (got + n > total) return fail(error, "More data arrived than expected.");
  if (got == 0 && n && data[0] != 0xE9) return fail(error, "That is not a Tap Deck firmware file.");
  finder.feed(data, n);
  mbedtls_sha256_update(&sha, data, n);
  if (Update.write(const_cast<uint8_t*>(data), n) != n) return fail(error, "Writing the new firmware failed.");
  got += n;
  return true;
}

bool finish(std::string& error) {
  if (!running) { error = "No update is running."; return false; }
  if (got != total) return fail(error, "The update is incomplete.");
  uint8_t sum[32];
  mbedtls_sha256_finish(&sha, sum);
  if (haveSha && memcmp(sum, want, 32) != 0) return fail(error, "The update was damaged on the way.");
  if (!finder.found()) return fail(error, "This firmware is for a different board.");
  if (!Update.end()) return fail(error, "The new firmware was not accepted.");
  mbedtls_sha256_free(&sha);
  Serial.printf("[update] done\n");
  running = false;
  return true;
}

void abort() {
  if (!running) return;
  Update.abort();
  mbedtls_sha256_free(&sha);
  running = false;
}

bool active() { return running; }
int percent() { return running && total ? (int)((uint64_t)got * 100 / total) : -1; }
uint32_t received() { return got; }

void confirmRunning() {
  const esp_partition_t* here = esp_ota_get_running_partition();
  esp_ota_img_states_t s;
  if (esp_ota_get_state_partition(here, &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_ota_mark_app_valid_cancel_rollback();
    Serial.printf("[update] new version accepted\n");
  }
}

}  // namespace updater
