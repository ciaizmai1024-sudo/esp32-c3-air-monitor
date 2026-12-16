#pragma once
#include <cstddef>
#include <cstring>
#include <vector>
using nvs_handle_t = int;
inline constexpr int ESP_OK = 0, NVS_READONLY = 1, NVS_READWRITE = 2;
inline bool nvs_sim_fail = false;
inline std::vector<char> nvs_sim, nvs_pending;
inline int nvs_open(const char *, int, nvs_handle_t *handle) { *handle = 1; return ESP_OK; }
inline void nvs_close(nvs_handle_t) {}
inline int nvs_get_blob(nvs_handle_t, const char *, void *dst, size_t *len) {
  if (*len != nvs_sim.size()) return 1;
  std::memcpy(dst, nvs_sim.data(), *len); return ESP_OK;
}
inline int nvs_set_blob(nvs_handle_t, const char *, const void *src, size_t len) {
  auto *bytes = static_cast<const char *>(src); nvs_pending.assign(bytes, bytes+len); return ESP_OK;
}
inline int nvs_commit(nvs_handle_t) {
  if (nvs_sim_fail) return 1;
  nvs_sim = nvs_pending;
  return ESP_OK;
}
