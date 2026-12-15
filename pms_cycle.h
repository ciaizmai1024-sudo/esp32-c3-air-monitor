#pragma once
#include <cstdint>

namespace air_monitor {
class PmsCycle {
 public:
  enum class Phase { Paused, Warming, Sampling, Sleeping };
  static constexpr uint32_t warmup_ms = 30000;

  Phase tick(uint32_t now, bool enabled, unsigned minutes, unsigned seconds, bool continuous = false) {
    if (!enabled) {
      running_ = false;
      return Phase::Paused;
    }
    if (!running_ || continuous_ != continuous || (!continuous_ && now - start_ >= period_)) {
      start_ = now;
      period_ = bounded(minutes, 2, 60) * 60000U;
      sample_ = bounded(seconds, 5, 60) * 1000U;
      running_ = true;
      continuous_ = continuous;
      warmed_ = false;
    }
    if (now - start_ >= warmup_ms)
      warmed_ = true;
    return phase(now);
  }

  Phase phase(uint32_t now) const {
    if (!running_)
      return Phase::Paused;
    const uint32_t age = now - start_;
    if (!warmed_ && age < warmup_ms)
      return Phase::Warming;
    if (continuous_)
      return Phase::Sampling;
    return age < warmup_ms + sample_ ? Phase::Sampling : Phase::Sleeping;
  }

  bool accepts(uint32_t now) const { return phase(now) == Phase::Sampling; }

 private:
  static unsigned bounded(unsigned x, unsigned low, unsigned high) {
    return x < low ? low : (x > high ? high : x);
  }
  uint32_t start_{0}, period_{0}, sample_{0};
  bool running_{false}, continuous_{false}, warmed_{false};

// ESPHome emits globals storage before user include headers. Keep the scheduler
// in this header and call it only from generated lambda bodies after includes.
inline PmsCycle &pms_controller() {
  static PmsCycle cycle;
  return cycle;
}
};
}
