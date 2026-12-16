#pragma once

#include "history_ring.h"
#include "web_access.h"
#include "history_page.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/log.h"

#include <cinttypes>
#include <cstdio>
#include <string>
#include <nvs.h>

namespace air_monitor::history {

inline constexpr const char *kNamespace = "air_hist_v1";
inline constexpr const char *kTag = "air_history";

inline void format_key(char (&key)[8], uint32_t epoch_day) {
  snprintf(key, sizeof(key), "d%03" PRIu32, slot(epoch_day));
}

inline void record(uint32_t uptime_ms, float temp, float humidity, float pm25) {
  const auto now = std::time(nullptr);
  if (!valid_time(now))
    return;
  const auto hour = static_cast<uint32_t>(now / kSecondsPerHour);
  static uint32_t recorded_hour = 0;
  static uint32_t attempted_hour = 0, attempted_at = 0;
  if (hour == recorded_hour || (hour == attempted_hour && uptime_ms - attempted_at < 300000))
    return;
  Sample s;
  if (!encode(temp, humidity, pm25, s))
    return;

  attempted_at = uptime_ms;
  attempted_hour = hour;
  nvs_handle_t handle;
  esp_err_t err = nvs_open(kNamespace, NVS_READWRITE, &handle);
  if (err != ESP_OK) {
    ESP_LOGW(kTag, "Cannot open history storage: %s", esp_err_to_name(err));
    return;
  }
  char key[8];
  format_key(key, hour / kHoursPerDay);
  Day day{};
  size_t size = sizeof(day);
  err = nvs_get_blob(handle, key, &day, &size);
  if (err == ESP_ERR_NVS_NOT_FOUND || (err == ESP_OK && size != sizeof(day))) {
    day = {};
    err = ESP_OK;
  }
  if (err == ESP_OK && insert(day, hour, s)) {
    err = nvs_set_blob(handle, key, &day, sizeof(day));
    if (err == ESP_OK)
      err = nvs_commit(handle);
  }
  nvs_close(handle);
  if (err == ESP_OK)
    recorded_hour = hour;
  else
    ESP_LOGW(kTag, "Cannot persist history: %s", esp_err_to_name(err));
}

class HistoryHandler final : public esphome::web_server_idf::AsyncWebHandler {
  using Request = esphome::web_server_idf::AsyncWebServerRequest;

 public:
  bool canHandle(Request *request) const override {
    if (request->method() != HTTP_GET)
      return false;
    char url_buf[Request::URL_BUF_SIZE];
    const auto path = request->url_to(url_buf);
    return path == "/history" || path == "/history/24h" ||
           path == "/history/7d" || path == "/history/180d";
  }

  bool isRequestHandlerTrivial() const override { return false; }

  void handleRequest(Request *request) override {
    if (!air_monitor::access::settings().authorize(request, request->method() == HTTP_GET)) return;
    char url_buf[Request::URL_BUF_SIZE];
    const auto path = request->url_to(url_buf);
    if (path == "/history") {
      auto *response = request->beginResponse(200, "text/html; charset=utf-8",
                                             reinterpret_cast<const uint8_t *>(kHistoryPage),
                                             sizeof(kHistoryPage) - 1);
      response->addHeader("Cache-Control", "no-store");
      request->send(response);
      return;
    }
    const bool daily = (path == "/history/180d");
    const uint32_t hours = (path == "/history/24h") ? 24 : 168;
    const auto now = std::time(nullptr);
    if (!valid_time(now)) {
      send_fresh(request, 503, "application/json", "{\"error\":\"clock\"}");
      return;
    }

    const uint32_t last_hour = now / kSecondsPerHour;
    const uint32_t last_day = last_hour / kHoursPerDay;
    const uint32_t first_hour = daily ? (last_day - kDays + 1) * kHoursPerDay : last_hour - hours + 1;
    const uint32_t first_day = first_hour / kHoursPerDay;

    nvs_handle_t handle;
    const esp_err_t open = nvs_open(kNamespace, NVS_READONLY, &handle);
    if (open != ESP_OK && open != ESP_ERR_NVS_NOT_FOUND) {
      send_fresh(request, 503, "application/json", "{\"error\":\"storage\"}");
      return;
    }
    std::string body;
    body.reserve((daily ? kDays : hours) * 30 + 64);
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "{\"end\":%" PRIu32 ",\"points\":[", last_hour * kSecondsPerHour);
    body += tmp;
    bool wrote = false;
    bool error = false;
    if (open == ESP_OK) {
      for (uint32_t day = first_day; day <= last_day; ++day) {
        Day record{};
        size_t size = sizeof(record);
        char key[8];
        format_key(key, day);
        const esp_err_t err = nvs_get_blob(handle, key, &record, &size);
        if (err == ESP_ERR_NVS_NOT_FOUND)
          continue;
        if (err != ESP_OK || size != sizeof(record)) {
          error = true;
          break;
        }
        if (record.epoch_day != day)
          continue;
        const auto hour0 = day * kHoursPerDay;
        const auto end = (day == last_day) ? last_hour - hour0 : kHoursPerDay - 1;
        if (daily) {
          append(body, wrote, hour0, average(record, end));
        } else {
          const auto begin = (day == first_day) ? first_hour - hour0 : 0;
          for (uint32_t h = begin; h <= end; ++h)
            append(body, wrote, hour0 + h, record.hours[h]);
        }
      }
      nvs_close(handle);
    }
    if (error) {
      send_fresh(request, 503, "application/json", "{\"error\":\"storage\"}");
      return;
    }
    body += "]}";
    send_fresh(request, 200, "application/json", body);
  }

 private:
  static void send_fresh(Request *request, int status, const char *type, const std::string &body) {
    auto *response = request->beginResponse(status, type, body);
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
  }

  static void append(std::string &out, bool &wrote, uint32_t hour, const Sample &s) {
    if (!s.valid())
      return;
    char tmp[40];
    snprintf(tmp, sizeof(tmp), "%s[%" PRIu32 ",%d,%u,%u]", wrote ? "," : "", hour * kSecondsPerHour,
             static_cast<int>(s.temp_tenths), static_cast<unsigned>(s.humidity_tenths),
             static_cast<unsigned>(s.pm25));
    out += tmp;
    wrote = true;
  }
};

inline void register_web() {
  static HistoryHandler handler;
  auto *base = esphome::web_server_base::global_web_server_base;
  if (base != nullptr)
    base->add_handler_without_auth(&handler);
}

}  // namespace air_monitor::history
