#include "os/hal/spi_lease.h"
#include <cassert>
#include <type_traits>
namespace {
struct Bus {
  bool locked=false;unsigned acquired=0,released=0;
  void beginTransaction(int settings) { assert(settings==7 && !locked);locked=true;++acquired; }
  void endTransaction() { assert(locked);locked=false;++released; }
};
bool earlyFailure(Bus& bus) { spi::Lease<Bus,int> lease(bus,7);return false; }
}
int main() {
  using Lease=spi::Lease<Bus,int>;
  static_assert(!std::is_copy_constructible<Lease>::value && !std::is_copy_assignable<Lease>::value,"Lease must not copy");
  Bus bus;assert(!earlyFailure(bus) && !bus.locked && bus.acquired==1 && bus.released==1);
  try { Lease lease(bus,7);throw 1; } catch(int error) { assert(error==1); }
  assert(!bus.locked && bus.acquired==2 && bus.released==2);
  { Lease lease(bus,7);assert(bus.locked); }
  assert(!bus.locked && bus.acquired==3 && bus.released==3);
}
