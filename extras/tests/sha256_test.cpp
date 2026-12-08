// The UNO R4 WiFi has neither mbedTLS nor BearSSL, so NextIoTSha256.h brings
// its own SHA-256 there. It fingerprints CAs (the console compares them) and
// must agree with the standard and with the server.
#define ARDUINO_UNOR4_WIFI 1
#include "NextIoTSha256.h"

#include <cstdio>
#include <string>

static std::string hexDigest(const std::string& text, size_t chunk) {
  NextIoTSha256 sha;
  for (size_t at = 0; at < text.size(); at += chunk) {
    const size_t count = text.size() - at < chunk ? text.size() - at : chunk;
    sha.update(reinterpret_cast<const uint8_t*>(text.data() + at), count);
  }
  uint8_t digest[32];
  sha.finish(digest);
  char out[65];
  for (int i = 0; i < 32; ++i) std::snprintf(out + 2 * i, 3, "%02x", digest[i]);
  return out;
}

int main() {
  struct Case {
    std::string text;
    const char* expected;
  };
  const Case cases[] = {
      // FIPS 180-2 vectors.
      {"", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"},
      {"abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"},
      {"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",
       "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1"},
      {std::string(1000000, 'a'), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0"},
      // 55, 56 and 64 bytes: where the padding needs one block or two.
      {std::string(55, 'x'), "d5e285683cd4efc02d021a5c62014694958901005d6f71e89e0989fac77e4072"},
      {std::string(56, 'x'), "04c26261370ee7541549d16dee320c723e3fd14671e66a099afe0a377c16888e"},
      {std::string(64, 'x'), "7ce100971f64e7001e8fe5a51973ecdfe1ced42befe7ee8d5fd6219506b5393c"},
      // The server's normalize_pem of a tiny PEM, as NextIoT fingerprints it.
      {"-----BEGIN-----\nAAA\n-----END-----", "cf156bea8699715d76feebb0c0813852b189b766ad13c36d946505e8da69524d"},
  };
  int failed = 0;
  for (const Case& c : cases) {
    for (size_t chunk : {size_t{1}, size_t{63}, size_t{64}, c.text.size() + 1}) {
      const std::string got = hexDigest(c.text, chunk);
      if (got != c.expected) {
        ++failed;
        std::printf("FAIL sha256 of %zu bytes in chunks of %zu: %s\n", c.text.size(), chunk, got.c_str());
      }
    }
  }
  std::printf("sha256: %s\n", failed ? "FAILED" : "ok");
  return failed ? 1 : 0;
}
