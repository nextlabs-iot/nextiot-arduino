// The update client on a pretend ESP32 (shim_esp32): what an install does to
// the task watchdog, a download that stops, and which builds it refuses.
#include "NextIoTOtaClient.h"

#include <cassert>
#include <iostream>
#include <string>

#include "NextIoTSettings.h"

namespace {

const char* const kCa = "-----BEGIN CERTIFICATE-----";

std::string base64(const std::string& input) {
  static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  std::string result;
  unsigned value = 0;
  int bits = -6;
  for (unsigned char c : input) {
    value = (value << 8) | c;
    bits += 8;
    while (bits >= 0) { result += alphabet[(value >> bits) & 63]; bits -= 6; }
  }
  if (bits > -6) result += alphabet[((value << 8) >> (bits + 8)) & 63];
  while (result.size() % 4) result += '=';
  return result;
}

enum class End { Refused, Restarted, Bitten };

struct Run {
  End end;
  std::string error;
  board::State state;
};

// A fresh board that checks once and is offered `build` while it runs 200.
Run check(const std::function<void(board::State&)>& setUp, const char* action = "update", unsigned build = 300,
          const char* url = "https://iot.example.org/api/v1", const char* ca = kCa) {
  board::state() = board::State();
  board::State& s = board::state();
  for (size_t index = 0; index < 40 * 1024; ++index) s.image += static_cast<char>(index * 7);
  for (int index = 0; index < 40; ++index) s.chunks.push_back({10, 1024});
  const std::string sha = nextiotSha256Hex(String(s.image));
  const std::string manifest = "{\"schema_version\":1,\"project\":{\"key\":\"pump\"},\"release\":{\"id\":7,\"build_number\":" +
                               std::to_string(build) + "},\"artifacts\":[{\"id\":9,\"type\":\"application\",\"sha256\":\"" + sha +
                               "\",\"size_bytes\":" + std::to_string(s.image.size()) + "}]}";
  s.offer = std::string("{\"action\":\"") + action + "\",\"release_id\":7,\"version\":\"0.0." + std::to_string(build) +
            "\",\"build_number\":" + std::to_string(build) + ",\"manifest_payload\":\"" + base64(manifest) +
            "\",\"manifest_signature\":\"c2ln\",\"signing_key_id\":\"key\",\"artifact_id\":9," +
            "\"download_url\":\"/api/v1/ota/artifacts/9\",\"download_token\":\"token\"}";
  setUp(s);
  s.lastFeed = s.now;

  NextIoTOtaConfig config;
  config.apiBaseUrl = url;
  config.rootCaPem = ca;
  config.projectKey = "pump";
  config.currentVersion = "0.2.0";  // build 200
  NextIoTOtaClient client(config, [](const String&, const String&, const String&) { return true; });
  End end = End::Refused;
  try {
    client.checkNow();
  } catch (const Restarted&) {
    end = End::Restarted;
  } catch (const WatchdogReset&) {
    end = End::Bitten;
  }
  return {end, client.lastError(), board::state()};
}

const std::vector<std::string> kInstalled = {"download_started", "download_completed", "install_started", "installed"};

void expect(const char* what, bool ok) {
  if (ok) return;
  std::cerr << "FAILED: " << what << std::endl;
  std::exit(1);
}

}  // namespace

int main() {
  // A weak link: 1 KB every 4 s, 160 s in all, while the sketch's loop task is
  // on a 10 s watchdog.
  Run run = check([](board::State& s) {
    s.subscribed = true;
    s.twdtTimeoutMs = 10000;
    for (auto& chunk : s.chunks) chunk.afterMs = 4000;
  });
  expect("a slow download outlives the task watchdog", run.end == End::Restarted);
  expect("the whole image was written", run.state.installed && run.state.flashed == run.state.image);
  expect("every step was reported", run.state.events == kInstalled);
  expect("the update is remembered for the confirmation", run.state.nvs["ota_pending"] == "7:300");
  // Each TLS connection takes about 45 KB on an ESP32: a second one at the
  // same time made updates fail, or restart boards with little memory.
  expect("one connection at a time", run.state.mostConnections == 1);

  // Every request takes 8 s (TLS on a weak link), and so does the last check.
  run = check([](board::State& s) {
    s.subscribed = true;
    s.twdtTimeoutMs = 10000;
    s.requestMs = 8000;
    s.verifyMs = 8000;
  });
  expect("slow requests and the final check outlive it too", run.end == End::Restarted);

  // Not on the watchdog, or no watchdog at all: nothing to reset. Asking a
  // stopped one prints an error, so it is asked once, not per piece.
  run = check([](board::State&) {});
  expect("an unwatched task is left alone", run.end == End::Restarted && run.state.feeds.empty() && run.state.statusCalls == 1);
  run = check([](board::State& s) { s.twdtRunning = false; });
  expect("a stopped watchdog is left alone", run.end == End::Restarted && run.state.feeds.empty() && run.state.statusCalls == 1);

  // Half the image, then silence. The download gives up after 20 s...
  const auto stalled = [](uint32_t timeoutMs) {
    return [timeoutMs](board::State& s) {
      s.subscribed = true;
      s.twdtTimeoutMs = timeoutMs;
      s.chunks.resize(20);
    };
  };
  run = check(stalled(60000));
  expect("a stalled download is given up", run.end == End::Refused && run.state.aborted && !run.state.installed);
  expect("and reported", run.state.events == std::vector<std::string>({"download_started", "download_failed"}));
  expect("one connection at a time then too", run.state.mostConnections == 1);
  expect("with the reason", run.error.find("stopped at 50 %") != std::string::npos);
  uint32_t silence = 0;
  for (size_t index = 1; index < run.state.feeds.size(); ++index) {
    silence = max(silence, run.state.feeds[index] - run.state.feeds[index - 1]);
  }
  expect("without resetting the watchdog while nothing arrived", silence >= 20000 && silence < 21000);
  // ...and a watchdog shorter than that still bites: waiting is not work.
  expect("a short watchdog still catches the stall", check(stalled(10000)).end == End::Bitten);

  // Older builds: only an explicit rollback from a verified server. A refusal
  // is not a failed update: servers offer the installed build once more right
  // after an update, and "failed" would undo a success.
  const auto plain = [](board::State&) {};
  for (const unsigned build : {100u, 200u}) {
    for (const char* action : {"update", "install"}) {
      run = check(plain, action, build);
      expect("an older or the same build is refused", run.end == End::Refused && run.state.flashed.empty());
      expect("and says why", run.error.find("explicit rollback") != std::string::npos);
      expect("without any event", run.state.events.empty());
    }
  }
  run = check(plain, "rollback", 100, "http://192.168.1.10:8005/api/v1", nullptr);
  expect("no rollback over http", run.end == End::Refused && run.state.events.empty());
  run = check(plain, "rollback", 100, "https://iot.example.org/api/v1", nullptr);
  expect("no rollback from an unverified server", run.end == End::Refused && run.state.events.empty());
  run = check(plain, "rollback", 100);
  expect("a rollback from a verified server installs", run.end == End::Restarted && run.state.events == kInstalled);

  // Online is what the sketch's network check says, when it gives one
  // (Ethernet: the Wi-Fi driver says disconnected all along).
  const auto checks = [](int wifiStatus, std::function<bool()> online) {
    board::state() = board::State();
    board::state().wifiStatus = wifiStatus;
    NextIoTOtaConfig config;
    config.apiBaseUrl = "https://iot.example.org/api/v1";
    config.currentVersion = "0.2.0";
    config.networkConnected = online;
    NextIoTOtaClient client(config, [](const String&, const String&, const String&) { return true; });
    client.begin();
    client.loop();
    return board::state().requests.size();
  };
  expect("a network check that says online is checked over", checks(WL_DISCONNECTED, [] { return true; }) == 1);
  expect("one that says offline is not", checks(WL_CONNECTED, [] { return false; }) == 0);
  expect("without one, Wi-Fi decides", checks(WL_CONNECTED, nullptr) == 1 && checks(WL_DISCONNECTED, nullptr) == 0);

  std::cout << "OTA client tests passed" << std::endl;
}
