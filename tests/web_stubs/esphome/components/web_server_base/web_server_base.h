#pragma once
#include <map>
#include <optional>
#include <string>
namespace esphome::web_server_idf {
struct AsyncWebServerRequest {
  std::string secret;
  bool challenged = false;
  std::map<std::string,std::string> headers;
  bool authenticate(const char *user, const char *pw) const { return std::string(user)=="air" && secret==pw; }
  void requestAuthentication() { challenged = true; }
  std::optional<std::string> get_header(const char *key) const {
    if (const auto found = headers.find(key); found != headers.end()) return found->second;
    return {};
  }
};
}
namespace esphome::web_server_base {
struct WebServerBase {
  const char *value = nullptr;
  void set_auth_password(const char *pw) { value = pw; }
};
}
