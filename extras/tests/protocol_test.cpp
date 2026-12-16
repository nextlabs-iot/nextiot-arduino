#include "NextIoTProtocol.h"
#include <cassert>
#include <iostream>
#include <string>

static std::string base64(const std::string& input) {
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

static std::string manifestJson(const char* type, const std::string& sha, unsigned size, unsigned artifactId = 9,
                                const char* project = "sensor") {
  return std::string("{\"schema_version\":1,\"project\":{\"key\":\"") + project +
         "\"},\"release\":{\"id\":7,\"build_number\":101},\"artifacts\":[{\"id\":" + std::to_string(artifactId) +
         ",\"type\":\"" + type + "\",\"sha256\":\"" + sha + "\",\"size_bytes\":" + std::to_string(size) + "}]}";
}

int main() {
  std::string json = manifestJson("application", std::string(64, 'a'), 1234);
  const std::string signedPayload = base64(json);
  std::vector<uint8_t> decoded;
  NextIoTJson selected;
  assert(nextiotReadSignedArtifact(signedPayload.c_str(), 7, 101, 9, "sensor", decoded, selected));
  assert(selected["sha256"].str() == std::string(64, 'a'));
  assert(selected["size_bytes"].uint() == 1234);
  // The selected artifact points into the caller's decoded bytes: it stays
  // valid while they do, whatever else happens on the heap.
  const std::vector<std::string> heapChurn(32, std::string(json.size(), 'x'));
  assert(selected["sha256"].str() == std::string(64, 'a'));
  assert(!nextiotReadSignedArtifact(signedPayload.c_str(), 8, 101, 9, "sensor", decoded, selected));
  assert(!nextiotReadSignedArtifact(signedPayload.c_str(), 7, 102, 9, "sensor", decoded, selected));
  assert(!nextiotReadSignedArtifact(signedPayload.c_str(), 7, 101, 8, "sensor", decoded, selected));
  assert(!nextiotReadSignedArtifact(signedPayload.c_str(), 7, 101, 9, "another-project", decoded, selected));
  assert(!selected.ok());
  for (const char* kind : {"bootloader", "partitions", "merged"}) {
    assert(!nextiotReadSignedArtifact(base64(manifestJson(kind, std::string(64, 'a'), 1234)).c_str(), 7, 101, 9, "sensor", decoded, selected));
  }
  assert(!nextiotReadSignedArtifact(base64(manifestJson("application", std::string(64, 'z'), 1234)).c_str(), 7, 101, 9, "sensor", decoded, selected));
  assert(!nextiotReadSignedArtifact(base64(manifestJson("application", std::string(63, 'a'), 1234)).c_str(), 7, 101, 9, "sensor", decoded, selected));
  assert(!nextiotReadSignedArtifact(base64(manifestJson("application", std::string(64, 'a'), 0)).c_str(), 7, 101, 9, "sensor", decoded, selected));
  assert(!nextiotReadSignedArtifact(base64("{\"schema_version\":1,").c_str(), 7, 101, 9, "sensor", decoded, selected));
  assert(!nextiotReadSignedArtifact("not base64!", 7, 101, 9, "sensor", decoded, selected));
  std::vector<uint8_t> bytes;
  assert(nextiotDecodeBase64("YQ==", 4, bytes) && bytes.size() == 1 && bytes[0] == 'a');
  assert(nextiotDecodeBase64("YWI=", 4, bytes) && bytes.size() == 2);
  for (const std::string invalid : {"YQ=", "YQ=A", "YR==", "====", "YQ==junk"})
    assert(!nextiotDecodeBase64(invalid.c_str(), invalid.size(), bytes));
  assert(!nextiotMayPinOfferedKey("http://iot.local", "CA"));
  assert(!nextiotMayPinOfferedKey("https://iot.local", ""));
  assert(!nextiotMayPinOfferedKey("https://iot.local", nullptr));
  assert(nextiotMayPinOfferedKey("https://iot.local", "CA"));
  assert(nextiotMqttFits(4040, 49, 4096));
  assert(!nextiotMqttFits(4041, 49, 4096));
  assert(!nextiotMqttFits(static_cast<size_t>(-1), 49, 4096));
  // A receipt for this batch ends it: delivered, or refused for good (sending
  // the same batch again only brings the same answer). Anything else is no
  // receipt and the batch is sent again.
  auto receipt = [](const char* text) {
    return nextiotReceipt(NextIoTJson::parse(text, std::strlen(text)), "dev-1-a");
  };
  assert(receipt("{\"external_batch_id\":\"dev-1-a\",\"normalized_count\":1,\"ingestion_status\":\"accepted\"}") ==
         NextIoTReceipt::Delivered);
  assert(receipt("{\"external_batch_id\":\"dev-1-a\",\"normalized_count\":3,\"ingestion_status\":\"accepted_with_warnings\"}") ==
         NextIoTReceipt::Delivered);
  // A heartbeat alone is stored as no value at all (seen on a real board: the
  // outbox stayed stuck behind it), and so is a batch sent again.
  assert(receipt("{\"external_batch_id\":\"dev-1-a\",\"normalized_count\":0,\"ingestion_status\":\"accepted\"}") ==
         NextIoTReceipt::Delivered);
  assert(receipt("{\"external_batch_id\":\"dev-1-a\",\"normalized_count\":0,\"ingestion_status\":\"accepted\",\"duplicate\":true}") ==
         NextIoTReceipt::Delivered);
  assert(receipt("{\"external_batch_id\":\"dev-1-a\",\"normalized_count\":0,\"ingestion_status\":\"quarantined\"}") ==
         NextIoTReceipt::Refused);
  assert(receipt("{\"external_batch_id\":\"dev-1-a\",\"normalized_count\":0,\"ingestion_status\":\"rejected\"}") ==
         NextIoTReceipt::Refused);
  // Not a receipt for this batch, or not one at all.
  assert(receipt("{\"external_batch_id\":\"dev-1-b\",\"normalized_count\":1,\"ingestion_status\":\"accepted\"}") ==
         NextIoTReceipt::None);
  assert(receipt("{\"normalized_count\":1,\"ingestion_status\":\"accepted\"}") == NextIoTReceipt::None);
  assert(receipt("{\"external_batch_id\":\"dev-1-a\",\"normalized_count\":1}") == NextIoTReceipt::None);
  assert(receipt("{\"external_batch_id\":\"dev-1-a\",\"ingestion_status\":7}") == NextIoTReceipt::None);
  assert(receipt("not json") == NextIoTReceipt::None);
  // A time stamp is never in the future: read in the same millisecond it was
  // taken, the time since it is 0 (or 1), not 49 days. (millis() | 1 was
  // 1 ms ahead on every even millisecond, which opened the setup portal at
  // boot and after a Wi-Fi drop.)
  for (uint32_t now : {0u, 1u, 1576u, 1577u, 60000u, 0xFFFFFFFEu, 0xFFFFFFFFu}) {
    const uint32_t stamp = nextiotStamp(now);
    assert(stamp != 0);
    assert(now - stamp <= 1);
    assert(static_cast<uint32_t>(now + 60000u) - stamp >= 60000u);
  }
  // A request NextIoT refused for good is dropped; one that may work later
  // (the secret, a timeout, too often, the server's own trouble) is kept.
  for (int status : {400, 404, 409, 410, 413, 422}) assert(nextiotRefusedForGood(status));
  for (int status : {-1, 0, 200, 202, 401, 408, 429, 500, 503}) assert(!nextiotRefusedForGood(status));
  // A log line NextIoT takes: at most 1000 bytes, never cut inside a UTF-8
  // character (an invalid line was refused, and held back every line after it).
  assert(nextiotLogLength("hello", 5) == 5);
  {
    std::string longLine(999, 'a');
    longLine += "\xD5\xA1";  // Armenian "a": two bytes, across the limit
    longLine += std::string(50, 'b');
    assert(nextiotLogLength(longLine.c_str(), longLine.size()) == 999);
    std::string ascii(1500, 'x');
    assert(nextiotLogLength(ascii.c_str(), ascii.size()) == 1000);
    std::string exact(1000, 'y');
    assert(nextiotLogLength(exact.c_str(), exact.size()) == 1000);
  }
  auto wifi =[](const char* ssid, const char* password, const char* savedSsid, const char* savedPassword,
                 bool keepSaved) {
    const NextIoTWifiChoice choice = nextiotChooseWifi(ssid, password, savedSsid, savedPassword, keepSaved);
    return std::string(choice.ssid) + "|" + choice.password;
  };
  // An open network named in the sketch never gets an old network's password.
  assert(wifi("Cafe", "", "Office", "office-pass", false) == "Cafe|");
  assert(wifi("Cafe", "", "", "", false) == "Cafe|");
  assert(wifi("Cafe", nullptr, "Office", "office-pass", false) == "Cafe|");
  // Not even the same network's: the sketch's "" is what it says.
  assert(wifi("Office", "", "Office", "office-pass", false) == "Office|");
  assert(wifi("Office", "new-pass", "Office", "office-pass", false) == "Office|new-pass");
  // An empty name uses the saved pair, open or not (one firmware for a fleet).
  assert(wifi("", "", "Office", "office-pass", false) == "Office|office-pass");
  assert(wifi(nullptr, nullptr, "Cafe", "", false) == "Cafe|");
  // The setup page keeps the saved password only for the saved network.
  assert(wifi("Office", "", "Office", "office-pass", true) == "Office|office-pass");
  assert(wifi("Cafe", "", "Office", "office-pass", true) == "Cafe|");

  // MQTT reconnects. When a second client uses the same ID, the broker hands
  // it the session and closes ours seconds after every connect. Reconnecting
  // every 5 s, with an HTTPS command request each time MQTT was down, kept
  // loop() busy most of the time.
  {
    NextIoTReconnect r;
    uint32_t now = 1000;
    assert(r.due(now) && r.downFor(now) == 0);
    r.attempted(now);
    r.opened(now + 1200);
    assert(r.downFor(now + 1300) == 0);
    for (int i = 0; i < 3; ++i) {
      now = r.lastAttempt + r.waitMs();
      assert(r.due(now));
      r.ended(now);  // taken over after a few seconds
      assert(r.waitMs() == 5000);  // not yet: a broker restart looks the same
      r.attempted(now);
      r.opened(now + 1200);
    }
    r.ended(now + 3000);
    assert(r.takenOver());
    assert(r.waitMs() == 10000);  // the fourth short one doubles the wait
    // ...up to a minute, not forever longer.
    for (int i = 0; i < 10; ++i) {
      r.connectedAt = 1;
      r.ended(2);
    }
    assert(r.waitMs() == 60000);
    // A connection that lasts clears it.
    r.attempted(100000);
    r.opened(101000);
    r.ended(101000 + NextIoTReconnect::kShortMs);
    assert(!r.takenOver() && r.waitMs() == 5000);
    // Failed attempts back off too, and a connect resets that.
    r.failed(0);
    r.failed(0);
    assert(r.waitMs() == 20000);
    r.opened(200000);
    assert(r.waitMs() == 5000);
  }
  {
    // Down since the first attempt, or since the connection ended.
    NextIoTReconnect r;
    r.attempted(5000);
    assert(r.downFor(5000 + 29999) == 29999);
    r.failed(0);
    r.attempted(40000);  // still down since 5000
    assert(r.downFor(40000) == 35000);
    r.opened(41000);
    r.ended(50000);
    assert(r.downFor(60000) == 10000);
    // millis() wraps after 49.7 days.
    NextIoTReconnect w;
    w.attempted(0xFFFFF000u);
    assert(w.downFor(0x1000u) == 0x2000u);
    // millis() == 0 is a real time, not "never".
    NextIoTReconnect z;
    z.attempted(0);
    assert(z.lastAttempt != 0 && !z.due(1000) && z.downFor(1000) == 1001);
  }
  // A network set on the device wins over the sketch's until the sketch
  // names another one. Before, the sketch's always won: a network set on the
  // phone page or over Serial was gone after the next restart.
  assert(nextiotDeviceWifiWins(true, "print-A", "print-A"));
  assert(!nextiotDeviceWifiWins(true, "print-B", "print-A"));  // new firmware, new network
  assert(!nextiotDeviceWifiWins(false, "print-A", "print-A"));
  assert(nextiotDeviceWifiWins(true, "", nullptr));             // the sketch names none
  // set_wifi: tried for 90 s, then back to the old network.
  assert(nextiotWifiTrial(false, false, 999999) == NextIoTWifiTrial::None);
  assert(nextiotWifiTrial(true, false, 89999) == NextIoTWifiTrial::Waiting);
  assert(nextiotWifiTrial(true, true, 5000) == NextIoTWifiTrial::Joined);
  assert(nextiotWifiTrial(true, false, 90000) == NextIoTWifiTrial::GiveUp);
  assert(nextiotValidWifi("Office", "") && nextiotValidWifi("Office", "12345678"));
  assert(!nextiotValidWifi("", "12345678") && !nextiotValidWifi("Office", "1234567"));
  assert(!nextiotValidWifi(std::string(33, 'n').c_str(), "") && !nextiotValidWifi("Office", std::string(64, 'p').c_str()));
  assert(nextiotValidWifi(std::string(32, 'n').c_str(), std::string(63, 'p').c_str()));

  // HTTPS takes over only after 30 s without MQTT, and only when allowed.
  assert(!nextiotUseHttpFallback(true, false, 0));
  assert(!nextiotUseHttpFallback(true, false, 29999));
  assert(nextiotUseHttpFallback(true, false, 30000));
  assert(!nextiotUseHttpFallback(true, true, 90000));
  assert(!nextiotUseHttpFallback(false, false, 90000));
  std::cout << "PASS: signed artifact binding, trust bootstrap, base64, packet bounds, ingestion receipts, open Wi-Fi,"
               " MQTT reconnect pacing\n";
}
