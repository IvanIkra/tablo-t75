#include "rollback.h"

#include <Arduino.h>
#include <esp_ota_ops.h>

// The core would confirm a new image before setup() even runs; the demo does it itself.
extern "C" bool verifyRollbackLater() { return true; }

namespace rollback {

// FW_VERSION of a normal build, "fw-<number>+<commit>", or of a demo, "fw-demo-<n>".
static bool versionAt(const uint8_t *p, size_t len, char *out, size_t n, bool *demo) {
  if (len < 8 || memcmp(p, "fw-", 3) != 0) return false;
  *demo = memcmp(p + 3, "demo-", 5) == 0;
  size_t i = 3;
  if (*demo) {
    i = 8;
    if (i >= len || !isdigit(p[i])) return false;
    while (i < len && isdigit(p[i])) i++;
  } else {
    if (!isdigit(p[i])) return false;
    while (i < len && (isdigit(p[i]) || p[i] == '.')) i++;
    if (i >= len || p[i] != '+') return false;  // the commit follows
  }
  snprintf(out, n, "%.*s", (int)i, (const char *)p);
  return true;
}

// Reads the slot in pieces that overlap by more than a version is long.
static bool findVersion(const esp_partition_t *part, char *out, size_t n, bool *demo) {
  constexpr size_t PIECE = 1024, OVERLAP = 32;
  static uint8_t buf[PIECE + OVERLAP];
  for (size_t at = 0; at < part->size; at += PIECE) {
    size_t len = min<size_t>(sizeof buf, part->size - at);
    if (esp_partition_read(part, at, buf, len) != ESP_OK) return false;
    for (size_t i = 0; i < len && i < PIECE; i++)
      if (buf[i] == 'f' && versionAt(buf + i, len - i, out, n, demo)) return true;
  }
  return false;
}

bool previous(char *version, size_t n, const char **why) {
  const esp_partition_t *other = esp_ota_get_next_update_partition(nullptr);
  esp_app_desc_t desc;
  esp_ota_img_states_t state;
  bool demo = false;
  *why = nullptr;
  if (!other || esp_ota_get_partition_description(other, &desc) != ESP_OK)
    *why = "The other slot holds no firmware";
  else if (esp_ota_get_state_partition(other, &state) == ESP_OK &&
           (state == ESP_OTA_IMG_INVALID || state == ESP_OTA_IMG_ABORTED))
    *why = "The firmware in the other slot failed to start before";
  else if (!findVersion(other, version, n, &demo))
    *why = "The other slot holds no Tablo firmware";
  else if (demo)
    *why = "The other slot holds another demo build";
  return !*why;
}

const char *select() {
  // Checks the whole image (its hash) before the boot record changes.
  esp_err_t err = esp_ota_set_boot_partition(esp_ota_get_next_update_partition(nullptr));
  if (err == ESP_OK) return nullptr;
  Serial.printf("rollback: %s\n", esp_err_to_name(err));
  return "The image in the other slot is damaged";
}

static bool onTrial = false;

void confirm() {
  esp_ota_img_states_t state;
  onTrial = esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
            state == ESP_OTA_IMG_PENDING_VERIFY;
  esp_err_t err = esp_ota_mark_app_valid_cancel_rollback();
  Serial.printf("rollback: demo confirmed (%s)%s\n", esp_err_to_name(err), onTrial ? ", was on trial" : "");
}

bool wasOnTrial() { return onTrial; }

}  // namespace rollback
