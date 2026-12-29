#include "power/gauge.h"
#include "platform/radio_board.h"
#include <WiFi.h>
#include <esp_bt.h>
#include <cassert>
#include <vector>

WifiFixture WiFi;
int modeResult, btStatus, failStep;
wifi_mode_t sdkMode;

namespace {
struct Bus {
  std::vector<int> bytes{0x10,0x0e,72,0,0x02,0,0xff};
  unsigned index = 0, writes = 0, waits = 0;
  int fail = -1;
  std::vector<uint8_t> data;
  void beginTransmission(uint8_t address) {
    assert(address == (index < 4 ? 0x55 : 0x6b));
    data.clear();
  }
  void write(uint8_t byte) { data.push_back(byte); }
  int endTransmission(bool stop=true) {
    if (stop) {
      assert(data.size() == 2 && data[0] == 9);
      ++writes;
    }
    return int(index) == fail;
  }
  size_t requestFrom(uint8_t address, size_t n, bool stop) {
    const int reg[] = {8,-1,44,-1,11,17,9};
    assert(stop && data.size() == 1 && data[0] == reg[index]);
    assert(n == (address == 0x55 ? 2 : 1));
    return n;
  }
  int read() { return bytes.at(index++); }
  power::ShutdownResult attempt() {
    return power::Gauge<Bus>(*this,0x55,0x6b).shutdown([&](unsigned ms) {
      assert(ms == 300);
      ++waits;
    });
  }
};

void battery() {
  using power::ShutdownResult;
  Bus good;
  const auto sample = power::Gauge<Bus>(good,0x55,0x6b).sample();
  assert(sample.millivolts == 3600 && sample.percent == 72);
  for (int control = 0; control < 256; ++control) {
    Bus b;
    b.bytes[6] = control;
    assert(b.attempt() == ShutdownResult::stillPowered);
    assert(b.writes == 1 && b.waits == 1 && b.data[1] == ((control & 0x54) | 0x20));
  }
  for (int index : {0,1,4,5,6}) {
    Bus b;
    b.bytes[index] = -1;
    assert(b.attempt() == ShutdownResult::unavailable && !b.writes && !b.waits);
  }
  for (int index : {6,7}) {
    Bus b;
    b.fail = index;
    assert(b.attempt() == ShutdownResult::unavailable && !b.waits);
    assert(b.writes == unsigned(index == 7));
  }
  Bus usb, unknown;
  usb.bytes[5] = 0x80;
  unknown.bytes[4] = 0xe0;
  assert(usb.attempt() == ShutdownResult::externalPower && !usb.writes);
  assert(unknown.attempt() == ShutdownResult::unavailable && !unknown.writes);
}

void radios() {
  using radio::State;
  modeResult = ESP_ERR_WIFI_NOT_INIT;
  assert(radio_board::wifiState() == State::off);
  modeResult = -1;
  assert(radio_board::wifiState() == State::unavailable);
  modeResult = ESP_OK;
  WiFi.change = false;
  assert(!radio_board::setWifi(true).applied);
  WiFi.change = true;
  assert(radio_board::setWifi(true).applied && !WiFi.persist && !WiFi.automatic);
  failStep = 1;
  assert(!radio_board::setBluetooth(true).applied);
  failStep = 2;
  assert(!radio_board::setBluetooth(true).applied);
  failStep = 0;
  assert(radio_board::setBluetooth(true).applied);
  failStep = 3;
  assert(!radio_board::setBluetooth(false).applied);
  failStep = 4;
  assert(!radio_board::setBluetooth(false).applied);
  failStep = 0;
  assert(radio_board::setBluetooth(true).applied);
  WiFi.accepted = false;
  assert(!radio_board::turnOff() && btStatus == ESP_BT_CONTROLLER_STATUS_IDLE);
  WiFi.accepted = true;
  assert(radio_board::turnOff());
}
}

int main() {
  battery();
  radios();
}
