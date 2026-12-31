// The core and its update module on a pretend ESP32 (shim_esp32), online
// over Wi-Fi or through the sketch's own network check (Ethernet, a modem).
#include "NextIoTCore.h"
#include "NextIoTOta.h"

#include <cstdlib>
#include <iostream>
#include <string>

namespace {

void expect(const char* what, bool ok) {
  if (ok) return;
  std::cerr << "FAILED: " << what << std::endl;
  std::exit(1);
}

std::string between(const std::string& text, const char* before) {
  const size_t at = text.find(before);
  if (at == std::string::npos) return std::string();
  const size_t from = at + std::strlen(before);
  return text.substr(from, text.find('"', from) - from);
}

// NextIoT: stores every batch, takes every log line and update event, and
// has no update to offer.
int server(const std::string& url, const std::string& body, std::string& response) {
  if (url.find("/telemetry/ingest/http") != std::string::npos) {
    response = "{\"external_batch_id\":\"" + between(body, "\"batch_id\":\"") + "\",\"ingestion_status\":\"accepted\"}";
    return 202;
  }
  if (url.find("/ota/events") != std::string::npos) {
    board::state().events.push_back(between(body, "\"event_type\":\""));
    return 200;
  }
  response.clear();
  return 204;
}

board::State& freshBoard() {
  board::state() = board::State();
  board::state().server = server;
  return board::state();
}

bool asked(const board::State& s, const char* path) {
  for (const std::string& url : s.requests) {
    if (url.find(path) != std::string::npos) return true;
  }
  return false;
}

size_t calls(const board::State& s, const std::string& call) {
  size_t count = 0;
  for (const std::string& made : s.wifiCalls) count += made == call;
  return count;
}

// loop() for `ms`, a pass every 100 ms.
void run(NextIoTCore& iot, uint32_t ms) {
  for (uint32_t waited = 0; waited < ms; waited += 100) {
    iot.loop();
    delay(100);
  }
}

const char* const kServer = "https://iot.example.org/api/v1";
const uint32_t kMinutes = 60UL * 1000UL;

}  // namespace

int main() {
  // ---- Wi-Fi, as it always was: joined by the library, asked of the driver.
  {
    board::State& s = freshBoard();
    s.wifiStatus = WL_DISCONNECTED;
    NextIoTCore iot(kServer, "pump-001", "secret");
    NextIoTOta ota(iot, "0.3.0", "pump");
    iot.setWifi("office", "password1");
    expect("Wi-Fi: begins", iot.begin());
    run(iot, 1000);
    expect("Wi-Fi: the library starts the radio and joins the network",
           calls(s, "mode") == 1 && calls(s, "begin office") == 1);
    expect("Wi-Fi: offline while the driver says so", !iot.networkConnected() && !iot.wifiConnected());
    expect("Wi-Fi: a reading waits", !iot.send("level", 1) && iot.queued() == 1);
    expect("Wi-Fi: and says Wi-Fi is down", iot.lastError().startsWith("Wi-Fi is not connected"));
    expect("Wi-Fi: no update check offline", !asked(s, "/ota/check"));

    s.wifiStatus = WL_CONNECTED;
    expect("Wi-Fi: online", iot.networkConnected() && iot.wifiConnected());
    expect("Wi-Fi: the signal is the radio's", iot.wifiRssi() == -60);
    run(iot, 200);
    expect("Wi-Fi: updates are checked once online", asked(s, "/ota/check"));
    expect("Wi-Fi: readings go", iot.send("level", 2) && iot.queued() == 0);
  }

  // ---- The sketch's network check: Wi-Fi is never started or configured.
  {
    board::State& s = freshBoard();
    s.wifiStatus = WL_DISCONNECTED;  // the radio is off
    bool online = false;
    NextIoTCore iot(kServer, "pump-001", "secret");
    NextIoTOta ota(iot, "0.3.0", "pump");
    // Asked for in any order: a network in the sketch, the Serial setup's
    // own request, then the check. None of the first two starts Wi-Fi.
    iot.setWifi("office", "password1");
    iot.manageWifi();
    iot.setNetworkCheck([&online]() { return online; });
    expect("check: has one", iot.hasNetworkCheck());
    expect("check: begins", iot.begin());
    expect("check: the library does not manage Wi-Fi", !iot.wifiManaged());
    run(iot, 2 * kMinutes);
    expect("check: offline while the check says so", !iot.networkConnected() && !iot.wifiConnected());
    expect("check: a reading waits", !iot.send("level", 1) && iot.queued() == 1);
    expect("check: and says the network is down", iot.lastError().startsWith("Network is not connected"));
    expect("check: no update check offline", !asked(s, "/ota/check"));

    online = true;  // while WiFi.status() still says disconnected
    expect("check: online when the check says so", iot.networkConnected() && iot.wifiConnected());
    expect("check: no Wi-Fi signal to give", iot.wifiRssi() == 0);
    run(iot, 200);
    expect("check: updates are checked once online", asked(s, "/ota/check"));
    expect("check: readings go, the waiting one too", iot.send("level", 2) && iot.queued() == 0);

    expect("check: switching Wi-Fi is refused", !iot.switchWifi("other", "password2"));
    expect("check: and says why", iot.lastError().indexOf("not on Wi-Fi") >= 0);
    online = false;
    run(iot, 5 * kMinutes);
    online = true;
    run(iot, 1000);
    expect("check: not one call to the radio, through all of it", s.wifiCalls.empty());

    iot.setNetworkCheck(nullptr);
    expect("check: kept when changed after begin()", iot.hasNetworkCheck());
    expect("check: and says so", iot.lastError().indexOf("before begin()") >= 0);
  }

  // ---- The first boot of an update: online through the check counts as the
  // health check, as Wi-Fi does...
  {
    board::State& s = freshBoard();
    s.wifiStatus = WL_DISCONNECTED;
    s.pendingVerify = true;
    s.nvs["ota_pending"] = "7:300";  // this build (0.3.0) was just installed
    NextIoTCore iot(kServer, "pump-001", "secret");
    NextIoTOta ota(iot, "0.3.0", "pump");
    iot.setNetworkCheck([]() { return true; });
    expect("health: begins", iot.begin());
    run(iot, 1000);
    expect("health: the new build is kept", s.markedValid && !s.rolledBack);
    expect("health: and confirmed to the server", s.events == std::vector<std::string>({"boot_confirmed"}));
    expect("health: nothing left pending", s.nvs.count("ota_pending") == 0);
    run(iot, 6 * kMinutes);
    expect("health: and never undone", !s.rolledBack);
  }

  // ...and a build that never gets online goes back to the one before.
  {
    board::State& s = freshBoard();
    s.wifiStatus = WL_CONNECTED;  // Wi-Fi up is not online when the check says no
    s.pendingVerify = true;
    s.nvs["ota_pending"] = "7:300";
    NextIoTCore iot(kServer, "pump-001", "secret");
    NextIoTOta ota(iot, "0.3.0", "pump");
    iot.setNetworkCheck([]() { return false; });
    expect("rollback: begins", iot.begin());
    run(iot, 4 * kMinutes);
    expect("rollback: not before the health timeout", !s.rolledBack && !s.markedValid);
    run(iot, 2 * kMinutes);
    expect("rollback: undone after it", s.rolledBack && !s.markedValid && s.requests.empty());
  }

  std::cout << "Core network tests passed" << std::endl;
}
