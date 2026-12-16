#include "../settings_bridge.h"
#include <cassert>
int main() {
  using namespace air_monitor::device_settings;
  unsigned n{};
  assert(parse_uint("5",2,60,n) && n==5);
  assert(!parse_uint("1",2,60,n));
  assert(!parse_uint("61",5,60,n));
  assert(!parse_uint("-5",2,60,n));
  assert(!parse_uint("5a",2,60,n));
  bool flag{};
  assert(parse_flag("1",flag) && flag);
  assert(!parse_flag("true",flag));
  Bridge test;
  const Values initial{5,40,true,false,false,true};
  const Values next{7,35,false,false,true,true};
  assert(!test.current() && !test.submit(next));
  test.observe(initial);
  assert(test.submit(next) && !test.submit(initial));
  assert(test.current()->minutes==5);
  const auto command = test.take();
  assert(command && command->minutes==7 && !test.take() && !test.submit(initial));
  test.observe(*command);
  auto s=json(*test.current());
  assert(s==R"({"minutes":7,"seconds":35,"monitor":false,"continuous":false,"oled_chinese":true,"automatic_updates":true})");
  assert(test.submit(initial));
}
