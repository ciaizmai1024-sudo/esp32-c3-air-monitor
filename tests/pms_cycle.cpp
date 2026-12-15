#include "../pms_cycle.h"
#include <cassert>
#include <cstdint>

int main() {
  using Cycle = air_monitor::PmsCycle;
  using P = Cycle::Phase;
  Cycle c;
  assert(c.phase(1000) == P::Paused);
  assert(c.tick(1000, true, 3, 10) == P::Warming);
  assert(!c.accepts(30999));
  assert(c.accepts(31000));
  assert(c.accepts(40999));
  assert(!c.accepts(41000));
  assert(c.tick(180999, true, 3, 10) == P::Sleeping);
  assert(c.tick(181000, true, 5, 20) == P::Warming);
  assert(c.tick(225000, true, 2, 5) == P::Sampling);  // changes apply next cycle
  assert(c.tick(225001, false, 2, 5) == P::Paused);
  assert(!c.accepts(225001));
  assert(c.tick(226000, true, 0, 0) == P::Warming);  // min clamped
  assert(c.accepts(260999));
  assert(!c.accepts(261000));
  assert(c.tick(346000, true, 100, 999) == P::Warming);  // max clamped
  assert(c.accepts(435999));
  assert(!c.accepts(436000));
  assert(c.tick(3945999, true, 100, 999) == P::Sleeping);
  assert(c.tick(3946000, true, 100, 999) == P::Warming);

  Cycle wrap;
  constexpr uint32_t start = UINT32_MAX - 20000;
  assert(wrap.tick(start, true, 3, 10) == P::Warming);
  assert(!wrap.accepts(start + 29999U));
  assert(wrap.accepts(start + 30000U));
  assert(!wrap.accepts(start + 40000U));
  assert(wrap.tick(start + 180000U, true, 3, 10) == P::Warming);
  assert(wrap.tick(start + 1000000U, true, 3, 10) == P::Warming); // delayed loop, no partial sample
}
