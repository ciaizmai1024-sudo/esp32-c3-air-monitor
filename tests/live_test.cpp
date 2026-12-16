#include "air_live.h"
#include <cassert>
#include <limits>
#include <thread>
using namespace air_monitor::live;
int main(){
  AirLive live;
  const auto waiting = R"({"pm25":null,"temp":null,"rh":null,"pm1":null,"pm10":null,"hcho":null,"phase":0})";
  assert(live.json()==waiting);
  assert(phase_from_status("Paused (last reading held)") == Phase::Paused);
  assert(phase_from_status("Warming up (last reading held)") == Phase::Warming);
  assert(phase_from_status("Sampling") == Phase::Sampling);
  assert(phase_from_status("Continuous sampling") == Phase::Continuous);
  assert(phase_from_status("Sleeping (last reading held)") == Phase::Sleeping);
  const View sample{
    {23,true},{-2.5,true},{0,true},{NAN,true},{23,false},{std::numeric_limits<float>::infinity(),true},Phase::Sleeping
  };
  const auto settled=R"({"pm25":23,"temp":-2.5,"rh":0,"pm1":null,"pm10":null,"hcho":null,"phase":5})";
  live.publish(sample);
  assert(live.json()==settled);
  std::thread writer([&] { for(int i=0;i<10000;i++) live.publish(i%2?sample:View{}); });
  for(int i=0;i<10000;i++) {const auto out=live.json(); assert(out==settled || out==waiting);}
  writer.join();
}
