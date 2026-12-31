#pragma once

// Only what the library may use: it reads whether its task is watched and
// resets the watchdog. Adding, removing, stopping or reconfiguring it is not
// here, so code that tried would not build.

#include "Arduino.h"
#include "esp_ota_ops.h"
typedef void* TaskHandle_t;

inline esp_err_t esp_task_wdt_status(TaskHandle_t) {
  auto& board = board::state();
  ++board.statusCalls;  // each call on a stopped watchdog prints an error line
  return board.twdtRunning && board.subscribed ? ESP_OK : 0x105;
}
inline esp_err_t esp_task_wdt_reset() {
  auto& board = board::state();
  board.feeds.push_back(board.now);
  board.lastFeed = board.now;
  return ESP_OK;
}
