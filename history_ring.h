#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <ctime>

namespace air_monitor::history {

inline constexpr uint32_t kDays = 180;
inline constexpr uint32_t kHoursPerDay = 24;
inline constexpr uint32_t kSecondsPerHour = 3600;
inline constexpr uint16_t kMissing = 65535;

struct Sample {
  int16_t temp_tenths = 0;
  uint16_t humidity_tenths = 0;
  uint16_t pm25 = kMissing;

  bool valid() const { return pm25 != kMissing; }
};

struct Day {
  uint32_t epoch_day = 0;
  std::array<Sample, kHoursPerDay> hours{};
};

static_assert(sizeof(Sample) == 6 && sizeof(Day) == 148);

inline bool valid_time(std::time_t t) { return t >= 1704067200 && t < 4102444800LL; }

inline bool encode(float temp, float humidity, float pm, Sample &s) {
  if (!std::isfinite(temp) || !std::isfinite(humidity) || !std::isfinite(pm) ||
      temp < -40 || temp > 85 || humidity < 0 || humidity > 100 || pm < 0 || pm > 10000)
    return false;
  s = {static_cast<int16_t>(std::lround(temp * 10)), static_cast<uint16_t>(std::lround(humidity * 10)),
       static_cast<uint16_t>(std::lround(pm))};
  return true;
}

inline uint32_t slot(uint32_t epoch_day) { return epoch_day % kDays; }

inline bool insert(Day &d, uint32_t epoch_hour, const Sample &s) {
  const uint32_t day = epoch_hour / kHoursPerDay;
  if (!s.valid() || d.epoch_day > day)  // A backward clock jump cannot replace a newer slot.
    return false;
  if (d.epoch_day != day) {
    d = {};
    d.epoch_day = day;
  }
  const auto h = epoch_hour % kHoursPerDay;
  if (d.hours[h].valid())
    return false;  // Keep the first accepted reading in each UTC hour, including after reboot.
  d.hours[h] = s;
  return true;
}

inline Sample average(const Day &d, uint32_t max_hour = kHoursPerDay - 1) {
  int32_t temp = 0;
  uint32_t humidity = 0, pm = 0, count = 0;
  for (uint32_t i = 0; i < kHoursPerDay && i <= max_hour; ++i) {
    const auto &h = d.hours[i];
    if (!h.valid())
      continue;
    temp += h.temp_tenths;
    humidity += h.humidity_tenths;
    pm += h.pm25;
    ++count;
  }
  if (!count)
    return {};
  const int32_t count_i = static_cast<int32_t>(count);
  return {static_cast<int16_t>(temp / count_i), static_cast<uint16_t>(humidity / count),
          static_cast<uint16_t>(pm / count)};
}
}  // namespace air_monitor::history
