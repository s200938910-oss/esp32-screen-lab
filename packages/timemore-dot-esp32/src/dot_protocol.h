#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace dot {
constexpr uint8_t Weight = 0x01;
constexpr uint8_t Timer = 0x02;
constexpr uint8_t Unit = 0x06;
constexpr uint8_t BrewMode = 0x08;
constexpr uint8_t StandardMode[] = {0x01, 0x00};
constexpr uint8_t EspressoWait[] = {0x03, 0x01};
constexpr uint8_t Tare = 0x0d;
constexpr uint8_t Model = 0x13;

inline uint16_t be16(const uint8_t* p) {
  return (uint16_t(p[0]) << 8) | p[1];
}

inline uint16_t crc16(const uint8_t* p, size_t count) {
  uint16_t crc = 0xffff;
  for (size_t i = 0; i < count; ++i) {
    crc ^= p[i];
    for (int bit = 0; bit < 8; ++bit) {
      crc = (crc >> 1) ^ ((crc & 1) ? 0xa001 : 0);
    }
  }
  return crc;
}

inline size_t encode(uint8_t* out, uint8_t op, uint8_t command,
                     const uint8_t* payload, uint8_t size) {
  out[0] = 0xa5;
  out[1] = 0x5a;
  out[2] = op;
  out[3] = command;
  out[4] = 0;
  out[5] = size;
  if (size) memcpy(out + 6, payload, size);
  const uint16_t crc = crc16(out, 6 + size);
  out[6 + size] = crc >> 8;
  out[7 + size] = crc & 0xff;
  return 8 + size;
}

struct WeightData {
  float grams;
  float flow;
  uint16_t clock;
  bool overload;
};

inline float gramFactor(uint8_t unit) {
  return unit == 1 ? 28.349523125f / 100.0f : 0.1f;
}

inline float decodeGrams(const uint8_t* p, uint8_t unit) {
  const uint16_t high = be16(p);
  const int32_t signedHigh = int32_t(high) - (high >= 0x8000 ? 65536 : 0);
  return (signedHigh * 65536 + be16(p + 2)) * gramFactor(unit);
}

inline WeightData decodeWeight(const uint8_t* p, size_t size, uint8_t unit) {
  const uint16_t low = be16(p + 4);
  const int32_t flow = int32_t(low) - (low >= 0x8000 ? 65536 : 0);
  return {decodeGrams(p, unit), flow * gramFactor(unit), be16(p + 6), size >= 9 && p[8] == 1};
}

inline bool isDotModel(const uint8_t* p, size_t size) {
  constexpr char model[] = "TES017";
  size_t visible = 0;
  for (size_t i = 0; i < size; ++i) {
    if (p[i] == 0) continue;
    if (visible >= sizeof(model) - 1 || p[i] != model[visible]) return false;
    ++visible;
  }
  return visible == sizeof(model) - 1;
}

// Length-based framing, as used by the APK for DOT notifications.
class Parser {
 public:
  void reset() { used_ = 0; }

  template <typename Callback>
  void feed(const uint8_t* data, size_t count, Callback onFrame) {
    for (size_t i = 0; i < count; ++i) {
      uint8_t byte = data[i];
      if (used_ == 0 && byte != 0xa5) continue;
      if (used_ == 1 && byte != 0x5a) {
        used_ = byte == 0xa5 ? 1 : 0;
        continue;
      }
      frame_[used_++] = byte;
      if (used_ < 6) continue;
      const size_t payloadSize = be16(frame_ + 4);
      if (payloadSize > sizeof(frame_) - 8 || frame_[2] < 1 || frame_[2] > 3) {
        used_ = byte == 0xa5 ? 1 : 0;
        continue;
      }
      if (used_ == payloadSize + 8) {
        onFrame(frame_[2], frame_[3], frame_ + 6, payloadSize);
        used_ = 0;
      }
    }
  }

 private:
  uint8_t frame_[136]{};
  size_t used_ = 0;
};
}  // namespace dot
