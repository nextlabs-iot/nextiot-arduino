// SHA-512 and Ed25519 verification against known answers (hashlib, RFC 8032,
// and signatures made by Python's cryptography package).
#include "NextIoTEd25519.h"

#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

static std::vector<uint8_t> hex(const std::string& text) {
  std::vector<uint8_t> out;
  for (size_t i = 0; i + 1 < text.size(); i += 2) out.push_back(static_cast<uint8_t>(std::stoul(text.substr(i, 2), nullptr, 16)));
  return out;
}

static std::string sha512Hex(const std::string& message, size_t chunk) {
  NextIoTSha512 sha;
  for (size_t i = 0; i < message.size(); i += chunk) {
    sha.update(reinterpret_cast<const uint8_t*>(message.data()) + i, std::min(chunk, message.size() - i));
  }
  uint8_t digest[64];
  sha.finish(digest);
  static const char* digits = "0123456789abcdef";
  std::string out;
  for (uint8_t b : digest) { out += digits[b >> 4]; out += digits[b & 15]; }
  return out;
}

struct Vector { const char* key; const char* signature; const char* message; };
static const Vector kVectors[] = {
  // RFC 8032 section 7.1, tests 1 and 2
  {"d75a980182b10ab7d54bfed3c964073a0ee172f3daa62325af021a68f707511a",
   "e5564300c360ac729086e2cc806e828a84877f1eb8e5d974d873e065224901555fb8821590a33bacc61e39701cf9b46bd25bf5f0595bbe24655141438e7a100b",
   ""},
  {"3d4017c3e843895a92b70aa74d1b7ebc9c982ccf2ec4968cc0cd55f12af4660c",
   "92a009a9f0d4cab8720e820b5f642540a2b27b5416503f8fb3762223ebdb69da085ac1e43e15996e458f3613d0f11d8c387b2eaeb4302aeeb00d291612bb0c00",
   "72"},
#include "ed25519_vectors.inc"
};

static bool verify(const std::vector<uint8_t>& key, const std::vector<uint8_t>& signature, const std::vector<uint8_t>& message) {
  return nextiotEd25519Verify(signature.data(), key.data(), message.empty() ? nullptr : message.data(), message.size());
}

int main() {
  assert(sha512Hex("", 1) == "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce47d0d13c5d85f2b0ff8318d2877eec2f63b931bd47417a81a538327af927da3e");
  assert(sha512Hex("abc", 1) == "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f");
  // Padding edges: 111 bytes fit one block with the length, 112 need two.
  assert(sha512Hex(std::string(111, 'a'), 7) == "fa9121c7b32b9e01733d034cfc78cbf67f926c7ed83e82200ef86818196921760b4beff48404df811b953828274461673c68d04e297b0eb7b2b4d60fc6b566a2");
  assert(sha512Hex(std::string(112, 'a'), 128) == "c01d080efd492776a1c43bd23dd99d0a2e626d481e16782e75d54c2503b5dc32bd05f0f1ba33e568b88fd2d970929b719ecbb152f58f130a407c8830604b70ca");
  assert(sha512Hex(std::string(1000, 'a'), 333) == "67ba5535a46e3f86dbfbed8cbbaf0125c76ed549ff8b0b9e03e0c88cf90fa634fa7b12b47d77b694de488ace8d9a65967dc96df599727d3292a8d9d447709c97");

  int checked = 0;
  for (const Vector& v : kVectors) {
    const std::vector<uint8_t> key = hex(v.key), signature = hex(v.signature), message = hex(v.message);
    assert(key.size() == 32 && signature.size() == 64);
    assert(verify(key, signature, message));
    // Any change to the message, R, S or the key is refused.
    std::vector<uint8_t> changed = message;
    changed.push_back(0);
    assert(!verify(key, signature, changed));
    if (!message.empty()) {
      changed = message;
      changed[changed.size() / 2] ^= 0x01;
      assert(!verify(key, signature, changed));
    }
    for (size_t at : {size_t(0), size_t(31), size_t(32), size_t(40), size_t(62)}) {
      std::vector<uint8_t> bad = signature;
      bad[at] ^= 0x04;
      assert(!verify(key, bad, message));
    }
    std::vector<uint8_t> otherKey = key;
    otherKey[5] ^= 0x10;
    assert(!verify(otherKey, signature, message));
    // S + L is the same point but not a canonical signature (malleability).
    static const uint8_t order[32] = {0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
                                      0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x10};
    std::vector<uint8_t> malleable = signature;
    unsigned carry = 0;
    for (int i = 0; i < 32; ++i) {
      const unsigned sum = malleable[32 + i] + order[i] + carry;
      malleable[32 + i] = static_cast<uint8_t>(sum);
      carry = sum >> 8;
    }
    if (!carry) assert(!verify(key, malleable, message));
    ++checked;
  }
  // Not a point on the curve.
  std::vector<uint8_t> notPoint(32, 0xff);
  notPoint[31] = 0x7f;
  assert(!verify(notPoint, hex(kVectors[0].signature), {}));
  assert(!nextiotEd25519Verify(nullptr, hex(kVectors[0].key).data(), nullptr, 0));
  std::cout << "PASS: SHA-512 and Ed25519 (" << checked << " signatures, tampering, S >= L, bad keys)\n";
}
