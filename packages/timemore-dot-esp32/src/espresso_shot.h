#pragma once

#include <algorithm>
#include <cstdint>

class EspressoShot {
 public:
  struct Point {
    uint16_t seconds;
    float grams;
  };

  void sample(uint16_t seconds, float grams) {
    if (!running_ || seconds < last_.seconds) {
      reset();
      running_ = true;
      append({0, 0});
    }
    last_ = {seconds, std::max(0.0f, grams)};
    auto& plotted = points_[count_ - 1];
    if (seconds == plotted.seconds) {
      plotted = last_;
    } else if (seconds - plotted.seconds >= interval_) {
      append(last_);
    }
  }

  bool stop() {
    if (!running_) return false;
    if (last_.seconds != points_[count_ - 1].seconds) append(last_);
    running_ = false;
    return true;
  }

  void reset() {
    running_ = false;
    interval_ = 1;
    count_ = 0;
    last_ = {};
  }

  bool running() const { return running_; }
  int count() const { return count_; }
  Point point(int index) const { return points_[index]; }
  Point last() const { return last_; }

 private:
  static constexpr int Capacity = 300;

  void append(Point point) {
    if (count_ == Capacity) {
      // Keep samples across the entire shot when it outlasts the initial interval.
      for (int i = 0; i < Capacity / 2; ++i) points_[i] = points_[2 * i];
      count_ = Capacity / 2;
      interval_ *= 2;
    }
    points_[count_++] = point;
  }

  Point points_[Capacity]{};
  Point last_{};
  int count_ = 0;
  int interval_ = 1;
  bool running_ = false;
};
