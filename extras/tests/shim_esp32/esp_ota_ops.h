#pragma once
#include "Arduino.h"
#ifndef ESP_OK
#define ESP_OK 0
typedef int esp_err_t;
#endif
struct esp_partition_t {};
enum esp_ota_img_states_t { ESP_OTA_IMG_VALID, ESP_OTA_IMG_PENDING_VERIFY };
inline const esp_partition_t* esp_ota_get_running_partition() { return nullptr; }
inline esp_err_t esp_ota_get_state_partition(const esp_partition_t*, esp_ota_img_states_t* state) {
  *state = board::state().pendingVerify ? ESP_OTA_IMG_PENDING_VERIFY : ESP_OTA_IMG_VALID;
  return ESP_OK;
}
inline esp_err_t esp_ota_mark_app_valid_cancel_rollback() {
  board::state().pendingVerify = false;
  board::state().markedValid = true;
  return ESP_OK;
}
inline void esp_ota_mark_app_invalid_rollback_and_reboot() {
  board::state().pendingVerify = false;
  board::state().rolledBack = true;
}
