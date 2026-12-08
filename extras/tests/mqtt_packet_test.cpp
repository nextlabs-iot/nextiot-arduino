// MQTT 3.1.1 packets the client sends and reads, byte for byte.
#include "NextIoTMqttPacket.h"

#include <cassert>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

using namespace NextIoTMqttPacket;

static std::vector<uint8_t> bytes(const uint8_t* data, size_t length) { return std::vector<uint8_t>(data, data + length); }

int main() {
  // Remaining length: the specification's boundaries.
  const struct { size_t value; std::vector<uint8_t> encoded; } lengths[] = {
      {0, {0x00}}, {127, {0x7F}}, {128, {0x80, 0x01}}, {16383, {0xFF, 0x7F}},
      {16384, {0x80, 0x80, 0x01}}, {2097151, {0xFF, 0xFF, 0x7F}}, {2097152, {0x80, 0x80, 0x80, 0x01}},
      {268435455, {0xFF, 0xFF, 0xFF, 0x7F}},
  };
  for (const auto& item : lengths) {
    uint8_t out[4];
    const size_t used = encodeLength(out, item.value);
    assert(bytes(out, used) == item.encoded);
    size_t back = 0;
    assert(decodeLength(item.encoded.data(), item.encoded.size(), back) == static_cast<int>(used) && back == item.value);
    if (used > 1) assert(decodeLength(item.encoded.data(), used - 1, back) == 0);  // needs more
  }
  uint8_t out[4];
  assert(encodeLength(out, 268435456) == 0);
  const uint8_t tooLong[5] = {0xFF, 0xFF, 0xFF, 0xFF, 0x01};
  size_t ignored = 0;
  assert(decodeLength(tooLong, 5, ignored) == -1);

  // CONNECT with user and password.
  uint8_t packet[256];
  size_t size = connect(packet, sizeof(packet), "dev", "dev", "pw", 30);
  const std::vector<uint8_t> expected = {
      0x10, 24, 0, 4, 'M', 'Q', 'T', 'T', 4, 0xC2, 0, 30,
      0, 3, 'd', 'e', 'v', 0, 3, 'd', 'e', 'v', 0, 2, 'p', 'w'};
  assert(bytes(packet, size) == expected);
  assert(connect(packet, 10, "dev", "dev", "pw", 30) == 0);  // does not fit

  // SUBSCRIBE, QoS 1.
  size = subscribe(packet, sizeof(packet), 0x1234, "a/b", 1);
  assert(bytes(packet, size) == std::vector<uint8_t>({0x82, 8, 0x12, 0x34, 0, 3, 'a', '/', 'b', 1}));

  // PUBLISH head and size, against nextiotMqttFits' bound (7 + topic + payload).
  uint8_t head[7];
  size = publishHead(head, 3, 5);
  assert(bytes(head, size) == std::vector<uint8_t>({0x30, 10, 0, 3}));
  assert(publishSize(3, 5) == 4 + 3 + 5);
  assert(publishSize(49, 4040) <= 4096);
  size = publishHead(head, 49, 4040);
  assert(size == 5);  // two length bytes

  // An incoming PUBLISH, QoS 0 and QoS 1.
  const uint8_t qos0[] = {0, 3, 'a', '/', 'b', '{', '}'};
  Publish message;
  assert(parsePublish(0x30, qos0, sizeof(qos0), message));
  assert(std::string(message.topic, message.topicLength) == "a/b" && message.qos == 0);
  assert(std::string(reinterpret_cast<const char*>(message.payload), message.payloadLength) == "{}");
  const uint8_t qos1[] = {0, 1, 't', 0x00, 0x07, 'x'};
  assert(parsePublish(0x32, qos1, sizeof(qos1), message));
  assert(message.qos == 1 && message.packetId == 7 && message.payloadLength == 1 && message.payload[0] == 'x');
  // Malformed: topic longer than the packet, missing packet id, QoS 2, not a PUBLISH.
  const uint8_t shortTopic[] = {0, 9, 'a'};
  assert(!parsePublish(0x30, shortTopic, sizeof(shortTopic), message));
  const uint8_t noId[] = {0, 1, 't', 0x00};
  assert(!parsePublish(0x32, noId, sizeof(noId), message));
  assert(!parsePublish(0x34, qos0, sizeof(qos0), message));
  assert(!parsePublish(0x40, qos0, sizeof(qos0), message));
  assert(!parsePublish(0x30, qos0, 1, message));
  std::cout << "PASS: MQTT packets (remaining length, CONNECT, SUBSCRIBE, PUBLISH out and in)\n";
}
