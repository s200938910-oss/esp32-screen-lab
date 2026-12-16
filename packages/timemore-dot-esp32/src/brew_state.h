#pragma once

#include <cmath>
#include <cstdint>

constexpr uint32_t SampleGapMs = 500;
constexpr uint32_t StablePowderMs = 2000;
constexpr float MinPowder = 0.3f;
constexpr float MaxPowder = 999.9f;
constexpr uint8_t DefaultRatio = 16;
constexpr int LowestRatio = 14;
constexpr int HighestRatio = 18;

enum class Link : uint8_t { Idle, Searching, Connecting, Ready, Missed };
enum class Command : uint8_t { Pair, Start, Pause, Reset, Tare, StandardMode, EspressoMode };
enum class Outcome : uint8_t { None, Success, Failed };
enum class EspressoStage : uint8_t { Idle, Waiting, Starting, Extracting, Finished };

struct ScaleState {
  Link link = Link::Idle;
  float grams = 0;
  float flow = 0;
  uint32_t sampledAt = 0;
  uint32_t sample = 0;
  uint16_t seconds = 0;
  bool running = false;
  bool overload = false;
  EspressoStage espresso = EspressoStage::Idle;
  float espressoResultGrams = NAN;
  uint32_t resultId = 0;
  Outcome outcome = Outcome::None;

  bool fresh(uint32_t now) const {
    return link == Link::Ready && sample != 0 && now - sampledAt <= SampleGapMs;
  }
};

class PowderWeighing {
 public:
  void clear() {
    phase_ = Phase::Baseline;
    added_ = 0;
  }

  // Call once for each fresh scale sample. A gap restarts the stability window.
  float sample(float grams, uint32_t at) {
    if (phase_ == Phase::Baseline || at - previousAt_ > SampleGapMs) {
      baseline_ = grams;
      phase_ = Phase::Waiting;
    }
    previousAt_ = at;
    added_ = grams - baseline_;
    if (added_ < MinPowder - 0.001f || added_ > MaxPowder + 0.001f) {
      phase_ = Phase::Waiting;
      return 0;
    }
    if (phase_ == Phase::Waiting || std::fabs(grams - stableWeight_) > 0.11f) {
      phase_ = Phase::Settling;
      stableWeight_ = grams;
      stableAt_ = at;
    }
    return settledMs() >= StablePowderMs ? std::round(added_ * 10.0f) / 10.0f : 0;
  }

  uint32_t settledMs() const {
    return phase_ == Phase::Settling ? previousAt_ - stableAt_ : 0;
  }

  bool settling() const { return phase_ == Phase::Settling; }
  float added() const { return added_ > 0 ? added_ : 0; }

 private:
  enum class Phase { Baseline, Waiting, Settling };
  Phase phase_ = Phase::Baseline;
  float baseline_ = 0;
  float added_ = 0;
  float stableWeight_ = 0;
  uint32_t previousAt_ = 0;
  uint32_t stableAt_ = 0;
};
