#pragma once

#include <cmath>
#include <cstdio>
#include <mutex>
#include <string>

namespace air_monitor::live {

enum class Phase { Waiting, Paused, Warming, Sampling, Continuous, Sleeping };

inline Phase phase_from_status(const std::string &status) {
  if (status == "Paused (last reading held)") return Phase::Paused;
  if (status == "Warming up (last reading held)") return Phase::Warming;
  if (status == "Sampling") return Phase::Sampling;
  if (status == "Continuous sampling") return Phase::Continuous;
  if (status == "Sleeping (last reading held)") return Phase::Sleeping;
  return Phase::Waiting;
}

struct Reading {
  float value{};
  bool available{};
};

struct View {
  Reading pm25{}, temp{}, rh{}, pm1{}, pm10{}, hcho{};
  Phase phase{Phase::Waiting};
};

class AirLive {
 public:
  // Called only by the ESPHome loop with filtered states. These must not be
  // read directly from ESP-IDF's HTTP server task.
  void publish(const View &view) {
    std::lock_guard<std::mutex> lock(mutex_);
    view_ = view;
  }

  std::string json() {
    View current;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      current = view_;
    }
    std::string out;
    out.reserve(180);
    out += "{\"pm25\":";
    append(out, current.pm25);
    out += ",\"temp\":";
    append(out, current.temp);
    out += ",\"rh\":";
    append(out, current.rh);
    out += ",\"pm1\":";
    append(out, current.pm1);
    out += ",\"pm10\":";
    append(out, current.pm10);
    out += ",\"hcho\":";
    append(out, current.hcho);
    out += ",\"phase\":";
    out += static_cast<char>('0' + static_cast<unsigned>(current.phase));
    out += '}';
    return out;
  }

 private:
  static void append(std::string &out, const Reading &r) {
    if (!r.available || !std::isfinite(r.value)) {
      out += "null";
      return;
    }
    char buf[24];
    const auto n = std::snprintf(buf, sizeof(buf), "%.7g", static_cast<double>(r.value));
    if (n <= 0 || n >= static_cast<int>(sizeof(buf)))
      out += "null";
    else
      out.append(buf, static_cast<size_t>(n));
  }

  std::mutex mutex_;
  View view_{};
};

inline AirLive &snapshot() {
  static AirLive live;
  return live;
}

}  // namespace air_monitor::live
