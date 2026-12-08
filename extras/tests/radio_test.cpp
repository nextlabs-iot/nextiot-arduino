// Native checks of the ESP-NOW radio codec (NextIoTRadio.cpp without crypto; the
// encrypted vectors are checked on the device by selfTest() and by the gateway
// project's Python reference).
#include "NextIoTRadio.h"
#include <cassert>
#include <cstring>
#include <iostream>

using namespace NextIoTRadio;

int main() {
  const char* failed = nullptr;
  const int failures = selfTest(&failed);
  if (failures) std::cerr << "selfTest failed: " << (failed ? failed : "?") << "\n";
  assert(failures == 0);

  // Uplink body: 13 records fit, 14 do not, lengths must match exactly.
  Status st = {0x0100, 1, 3000, 60, 180, 0, 0, 0, 0};
  Record recs[kMaxRecords + 1] = {};
  uint8_t buf[kMaxPlaintext + kRecordLen];
  assert(encodeUplink(st, recs, kMaxRecords, buf) == kStatusLen + kMaxRecords * kRecordLen);
  assert(kStatusLen + kMaxRecords * kRecordLen + kHeaderLen + kTagLen <= kMaxFrame);
  assert(encodeUplink(st, recs, kMaxRecords + 1, buf) == 0);
  size_t len = encodeUplink(st, recs, 2, buf);
  uint8_t n = 0;
  assert(decodeUplink(buf, len, nullptr, nullptr, &n) == OK && n == 2);
  assert(decodeUplink(buf, len + 1, nullptr, nullptr, nullptr) == E_FORMAT);
  buf[kStatusLen + 12] = 4;  // state out of range
  assert(decodeUplink(buf, len, nullptr, nullptr, nullptr) == E_FORMAT);

  // Header: foreign traffic is told apart from a wrong version.
  uint8_t frame[kMaxFrame] = {};
  Header h = {DATA, 0, {1, 2, 3, 4, 5, 6}, {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}, 7, 42};
  packHeader(h, frame);
  Header out;
  assert(parseHeader(frame, kHeaderLen + kTagLen, &out) == OK && out.seq == 42 && out.boot == 7);
  assert(parseHeader(frame, kHeaderLen + kTagLen - 1, &out) == E_FOREIGN);
  frame[1] = 2;
  assert(parseHeader(frame, kHeaderLen + kTagLen, &out) == E_VERSION);
  frame[1] = kVersion;
  frame[0] = 0;
  assert(parseHeader(frame, kHeaderLen + kTagLen, &out) == E_FOREIGN);

  // Nonce: src MAC bytes 2..5 | boot | seq, little-endian.
  uint8_t iv[12];
  nonce(h.src, 1, 2, iv);
  const uint8_t want[12] = {3, 4, 5, 6, 1, 0, 0, 0, 2, 0, 0, 0};
  assert(std::memcmp(iv, want, 12) == 0);

  // Serial lines.
  char line[64] = "{\"t\":\"ping\",\"n\":3}";
  assert(lineSeal(line, std::strlen(line), sizeof(line)) > 0);
  line[std::strlen(line) - 1] = '\0';
  char damaged[64];
  std::strcpy(damaged, line);
  damaged[13] = '4';
  assert(lineCheck(damaged) == -1);
  long v = 0;
  assert(lineCheck(line) == 1 && jsonLong(line, "n", &v) && v == 3);
  char log[] = "E (12) wifi: x";
  assert(lineCheck(log) == 0);
  char small[8] = "{}";
  assert(lineSeal(small, 2, sizeof(small)) == 0);  // no room for *XXXX\n and NUL

  // Helpers.
  uint8_t mac[6];
  char text[18];
  assert(parseMac("24:0a:c4:12:34:56", mac) && !parseMac("24:0a:c4:12:34", mac) && !parseMac("24:0a:c4:12:34:5g", mac));
  parseMac("24:0a:c4:12:34:56", mac);
  macToString(mac, text);
  assert(std::strcmp(text, "24:0A:C4:12:34:56") == 0);
  uint8_t key[2];
  assert(hexDecode("a1B2", key, 2) && key[0] == 0xA1 && key[1] == 0xB2 && !hexDecode("a1b", key, 2));
  assert(configValid(3500, 60, 180) && !configValid(3500, 5, 180) && !configValid(13000, 60, 180));
  std::cout << "radio codec checks passed\n";
  return 0;
}
