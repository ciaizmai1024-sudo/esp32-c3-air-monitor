#include "../ota_version.h"
#include <cassert>

int main() {
  using air_monitor::is_newer_stable;
  assert(is_newer_stable("1.10.0", "1.9.9"));
  assert(is_newer_stable("2.0.0", "1.99.99"));
  assert(!is_newer_stable("1.0.0", "1.0.0"));
  assert(!is_newer_stable("1.0.0", "1.0.1"));
  for (const char *bad : {"v2.0.0", "2.0.0-beta.1", "2.0.0 ", "2.0", ".2.0", "2..0",
                          "2.0.0.0", "02.0.0", "9999999999.0.0", "", "2.+0.0"})
    assert(!is_newer_stable(bad, "1.0.0"));
  assert(!is_newer_stable("2.0.0", "bad"));
}
