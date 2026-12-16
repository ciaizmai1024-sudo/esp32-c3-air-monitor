#include "../web_access.h"
#include <cassert>
#include <string>
int main() {
  using namespace air_monitor::access;
  assert(!valid_password("")); assert(!valid_password("abcdefgh "));
  assert(valid_password("abcD0123_-")); assert(!valid_password("abcdefghijklmnopq"));
  const Password legacy{"11223344AABBCCDD"};
  Settings access;
  esphome::web_server_base::WebServerBase base;
  access.begin(legacy, &base);
  assert(!access.public_read() && std::string(base.value)==legacy.data());
  Request request;
  assert(!access.authorize(&request, true) && request.challenged);
  request.secret = legacy.data();
  assert(access.authorize(&request, false));
  nvs_sim_fail = true;
  assert(!access.update("newPassword2", true));
  assert(!access.public_read() && std::string(base.value)==legacy.data());
  nvs_sim_fail = false;
  assert(access.update("newPassword2", true));
  assert(std::string(base.value)=="newPassword2");
  request.secret.clear();
  assert(access.authorize(&request, true));
  assert(!access.authorize(&request, false));
  request.secret = "newPassword2";
  assert(access.authorize(&request, false));
  Settings rebooted; rebooted.begin(legacy, &base);
  assert(rebooted.public_read() && std::string(base.value)=="newPassword2");
  assert(rebooted.update(nullptr, false));
  assert(!rebooted.public_read() && std::string(base.value)=="newPassword2");
  request.headers={{"Host","10.0.0.1"},{"Origin","http://10.0.0.1"},{"Sec-Fetch-Site","same-origin"}};
  assert(own_browser_origin(&request));
  request.headers["Origin"]="http://other.test";
  assert(!own_browser_origin(&request));
  request.headers.erase("Origin");
  assert(!own_browser_origin(&request));
}
