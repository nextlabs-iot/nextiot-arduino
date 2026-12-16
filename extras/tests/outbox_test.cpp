#include "NextIoTOutbox.h"
#include <cassert>
#include <iostream>
#include <string>

// A fixed, readable stamp: "@<seconds>", enough to see which time was used.
static String stampOf(time_t at, void* context) {
  ++*static_cast<int*>(context);
  return String("@") + String(static_cast<unsigned long>(at));
}

static std::vector<NextIoTOutbox::Reading> tenValues(double celsius) {
  return {
      {"Temperature (indoor)", String(std::to_string(celsius)), "°C"},
      {"Humidity (indoor)", "32.5", "%"},
      {"Temperature (outdoor)", "23.25", "°C"},
      {"Humidity (outdoor)", "34.2", "%"},
      {"CO2", "1080", "ppm"},
      {"Illuminance", "341.0", "lx"},
      {"Light (raw, visible)", "740", ""},
      {"Light (raw, full spectrum)", "1210", ""},
      {"rssi", "-38", ""},
      {"free_heap", "143276", ""},
  };
}

int main() {
  int stamps = 0;
  const time_t t = 1765876800;  // 2025-12-16, any time with the clock set

  // The same JSON the outbox always sent: time, metrics in order, units only
  // for the values that have one.
  {
    NextIoTOutbox box;
    assert(box.push(t, 1000, {{"t", "23.5", "°C"}, {"ok", "true", ""}, {"name", "\"lab\"", ""}}));
    assert(box.size() == 1);
    const String json = box.sampleJson(0, t + 60, 61000, stampOf, &stamps);
    assert(json == "{\"measured_at\":\"@1765876800\",\"metrics\":{\"t\":23.5,\"ok\":true,\"name\":\"lab\"},"
                   "\"units\":{\"t\":\"°C\"}}");
    assert(box.push(t, 0, {{"n", "1", ""}}));
    assert(box.sampleJson(1, t, 0, stampOf, &stamps) == "{\"measured_at\":\"@1765876800\",\"metrics\":{\"n\":1}}");
  }

  // Taken before the clock was set: dated from its age once the clock is set.
  {
    NextIoTOutbox box;
    assert(box.push(0, 5000, {{"t", "1", ""}}));
    assert(box.sampleJson(0, 0, 65000, stampOf, &stamps) == "{\"metrics\":{\"t\":1}}");  // clock still not set
    assert(box.sampleJson(0, t, 65000, stampOf, &stamps) ==
           "{\"measured_at\":\"@" + std::to_string(t - 60) + "\",\"metrics\":{\"t\":1}}");
    // millis() wrapped around between the reading and now (49.7 days).
    NextIoTOutbox wrapped;
    assert(wrapped.push(0, 0xFFFFFC18u, {{"t", "1", ""}}));  // 1 s before the wrap
    assert(wrapped.sampleJson(0, t, 9000, stampOf, &stamps) ==
           "{\"measured_at\":\"@" + std::to_string(t - 10) + "\",\"metrics\":{\"t\":1}}");
    // takenMs 0: never dated (the caller had no time for it).
    NextIoTOutbox undated;
    assert(undated.push(0, 0, {{"t", "1", ""}}));
    assert(undated.sampleJson(0, t, 9000, stampOf, &stamps) == "{\"metrics\":{\"t\":1}}");
  }

  // JSON samples (the flash outbox) come back as they went in.
  {
    NextIoTOutbox box;
    box.pushJson("{\"measured_at\":\"2026-12-16T13:00:00+04:00\",\"metrics\":{\"t\":1}}");
    assert(box.sampleJson(0, t, 0, stampOf, &stamps) ==
           "{\"measured_at\":\"2026-12-16T13:00:00+04:00\",\"metrics\":{\"t\":1}}");
  }

  // An hour of ten values every 10 s: about 50 KB on an ESP32
  // (57 KB here, where a string object is 32 bytes, not 16); as JSON it took
  // three times that.
  {
    NextIoTOutbox box;
    size_t asJson = 0;
    for (int i = 0; i < 360; ++i) {
      assert(box.push(t + i * 10, 1000 + i * 10000u, tenValues(22.95 + i * 0.01)));
    }
    for (size_t i = 0; i < box.size(); ++i) asJson += box.sampleJson(i, t, 0, stampOf, &stamps).length() + 16;
    std::cout << "360 readings: " << box.bytes() << " bytes compact, " << asJson << " bytes as JSON" << std::endl;
    assert(box.bytes() < 60000);
    assert(asJson > 2.5 * box.bytes());
    // Dropping from the front keeps the rest in order.
    box.dropFront(359);
    assert(box.size() == 1);
    assert(box.sampleJson(0, t, 0, stampOf, &stamps).find("\"measured_at\":\"@" + std::to_string(t + 3590) + "\"") !=
           std::string::npos);
    box.dropFront(5);
    assert(box.empty());
    assert(box.bytes() == 0);  // names go with the last reading
  }

  // At most 253 different names and units at once; then a reading is refused.
  {
    NextIoTOutbox box;
    for (int i = 0; i < 253; ++i) {
      assert(box.push(t, 0, {{String(std::string("k") + std::to_string(i)), "1", ""}}));
    }
    assert(!box.push(t, 0, {{"one-too-many", "1", ""}}));
    assert(box.size() == 253);
    assert(box.push(t, 0, {{"k7", "2", ""}}));  // a known name still fits
  }

  assert(stamps > 0);
  std::cout << "outbox: ok\n";
  return 0;
}
