#pragma once

namespace spi {
// Scope only operations whose SDK does not already acquire the SPI transaction.
template <class Bus, class Settings>
class Lease {
 public:
  Lease(Bus& bus, const Settings& settings) : bus_(bus) {
    bus_.beginTransaction(settings);
  }
  ~Lease() { bus_.endTransaction(); }

  Lease(const Lease&) = delete;
  Lease& operator=(const Lease&) = delete;

 private:
  Bus& bus_;
};
}
