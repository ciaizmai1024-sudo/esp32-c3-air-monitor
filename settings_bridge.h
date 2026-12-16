#pragma once
#include <cstdio>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>

namespace air_monitor::device_settings {
struct Values {
  unsigned minutes{}, seconds{};
  bool monitor{}, continuous{}, oled_chinese{}, automatic_updates{};
};

inline bool parse_uint(std::string_view text, unsigned min, unsigned max, unsigned &out) {
  if (text.empty() || text.size() > 2) return false;
  unsigned n = 0;
  for (char c : text) {
    if (c < '0' || c > '9') return false;
    n = n * 10 + static_cast<unsigned>(c - '0');
  }
  if (n < min || n > max) return false;
  out = n;
  return true;
}

inline bool parse_flag(std::string_view text, bool &out) {
  if (text != "0" && text != "1") return false;
  out = (text == "1");
  return true;
}

inline std::string json(const Values &v) {
  const auto b = [](bool on) { return on ? "true" : "false"; };
  char buf[148];
  std::snprintf(buf, sizeof(buf),
      R"({"minutes":%u,"seconds":%u,"monitor":%s,"continuous":%s,"oled_chinese":%s,"automatic_updates":%s})",
      v.minutes, v.seconds, b(v.monitor), b(v.continuous), b(v.oled_chinese), b(v.automatic_updates));
  return buf;
}

// HTTP thread only enqueues a validated request. The component loop applies it.
class Bridge {
 public:
  bool submit(const Values &next) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!current_ || pending_) return false;
    pending_ = next;
    return true;
  }
  std::optional<Values> take() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (claimed_ || !pending_) return {};
    claimed_ = true;
    return pending_;
  }
  void observe(const Values &current) {
    std::lock_guard<std::mutex> lock(mutex_);
    current_ = current;
    if (claimed_) {
      pending_.reset();
      claimed_ = false;
    }
  }
  std::optional<Values> current() {
    std::lock_guard<std::mutex> lock(mutex_);
    return current_;
  }
 private:
  std::mutex mutex_;
  std::optional<Values> current_, pending_;
  bool claimed_{};
};

inline Bridge &bridge() {
  static Bridge instance;
  return instance;
}
}  // namespace air_monitor::device_settings
