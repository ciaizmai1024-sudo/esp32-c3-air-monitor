#include "../history_ring.h"

#include <cassert>
#include <limits>

int main() {
  using namespace air_monitor::history;
  assert(!valid_time(0));
  assert(valid_time(1767225600));
  Day d;
  assert(!average(d).valid());
  Sample a,b;
  assert(!encode(std::numeric_limits<float>::quiet_NaN(),40,12,a));
  assert(!encode(18,101,12,a));
  assert(!encode(18,60,-1,a));
  assert(encode(-5.2,60.1,12,a));
  assert(encode(7.2,59.9,16,b));
  const uint32_t start = 20400 * 24;
  assert(insert(d,start,a));
  assert(!insert(d,start,b));
  assert(insert(d,start+3,b));
  assert(d.hours[0].temp_tenths == -52);
  assert(!d.hours[1].valid());  // No interpolated writes.
  assert(average(d).temp_tenths == 10);
  assert(average(d).humidity_tenths == 600);
  assert(average(d).pm25 == 14);
  assert(average(d,2).temp_tenths == -52);
  assert(slot(20400)==slot(20400+180));
  assert(insert(d,start+180*24,b));  // Same NVS slot overwrites the expired day's samples.
  assert(d.epoch_day==20580);
  assert(d.hours[0].pm25==16);
  assert(!d.hours[3].valid());
  assert(!insert(d,start+1,a));     // Clock jump backwards cannot overwrite newer day.
  assert(!insert(d,start+180*24+3,{}));
}
