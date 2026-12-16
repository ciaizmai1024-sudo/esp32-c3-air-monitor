#pragma once
#include <array>
#include <atomic>
#include <cstddef>
#include <cstring>
#include <mutex>
#include <string_view>
#include <nvs.h>
#include "esphome/components/web_server_base/web_server_base.h"

namespace air_monitor::access {
using Request = esphome::web_server_idf::AsyncWebServerRequest;
using Password = std::array<char,17>;
inline constexpr const char *kUser = "air";
inline constexpr char kNs[] = "air_web_v2";
inline constexpr char kKey[] = "settings";

inline bool valid_password(std::string_view str) {
  if (str.size() < 8 || str.size() > 16) return false;
  for (const char c : str) {
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
          (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
  }
  return true;
}

struct Record {
  Password password{};
  uint8_t public_read{};
};

class Settings {
 public:
  void begin(const Password &legacy, esphome::web_server_base::WebServerBase *base) {
    Record saved;
    nvs_handle_t handle;
    if (nvs_open(kNs, NVS_READONLY, &handle) == ESP_OK) {
      size_t length = sizeof(saved);
      const auto err = nvs_get_blob(handle, kKey, &saved, &length);
      nvs_close(handle);
      if (err != ESP_OK || length != sizeof(saved) || saved.public_read > 1 ||
          saved.password.back() != 0 || !valid_password(saved.password.data())) saved = {};
    }
    if (!saved.password[0]) saved.password = legacy;
    apply(saved);
    // The native settings and OTA middleware use this same stable buffer.
    base->set_auth_password(record_.password.data());
  }

  bool update(const char *new_password, bool public_read) {
    Record next;
    next.password = password();
    if (new_password != nullptr && *new_password) {
      if (!valid_password(new_password)) return false;
      next.password.fill(0);
      std::memcpy(next.password.data(), new_password, std::strlen(new_password));
    }
    next.public_read = public_read ? 1 : 0;
    if (next.password == password() && public_read == this->public_read()) return true;
    nvs_handle_t handle;
    if (nvs_open(kNs, NVS_READWRITE, &handle) != ESP_OK) return false;
    auto err = nvs_set_blob(handle, kKey, &next, sizeof(next));
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    if (err != ESP_OK) return false;
    apply(next);
    return true;
  }

  Password password() {
    std::lock_guard<std::mutex> lock(mutex_);
    return record_.password;
  }

  bool public_read() const { return public_read_.load(std::memory_order_acquire); }

  bool authorize(Request *request, bool read_only) {
    if (read_only && public_read()) return true;
    const auto secret = password();
    if (secret[0] && request->authenticate(kUser, secret.data())) return true;
    request->requestAuthentication();
    return false;
  }

 private:
  void apply(const Record &record) {
    std::lock_guard<std::mutex> lock(mutex_);
    record_ = record;
    public_read_.store(record_.public_read != 0, std::memory_order_release);
  }
  std::mutex mutex_;
  Record record_{};
  std::atomic<bool> public_read_{false};
};

inline Settings &settings() {
  static Settings value;
  return value;
}

inline bool own_browser_origin(Request *request) {
  const auto site = request->get_header("Sec-Fetch-Site");
  const auto origin = request->get_header("Origin");
  const auto host = request->get_header("Host");
  return origin && host && *origin == "http://" + *host && (!site || *site == "same-origin");
}
}  // namespace air_monitor::access
