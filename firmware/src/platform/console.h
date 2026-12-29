#pragma once
#include <Arduino.h>

#ifdef ATLAS_USB_GADGET
#include "class/cdc/cdc_device.h"

// The pinned USBCDC::write spins on a full 64-byte FIFO, even with a zero
// lock timeout. Keep complete diagnostics in a bounded loop-owned buffer.
// Pump at most one FIFO load per tick, without waiting for a serial reader.
class GadgetConsole : public Print {
 public:
  void setTxTimeoutMs(uint32_t timeout) { Serial.setTxTimeoutMs(timeout); }
  void begin(unsigned long rate) { Serial.begin(rate); }
  explicit operator bool() const { return tud_cdc_connected(); }
  int availableForWrite() override {
    return tud_cdc_connected() ? int(sizeof(bytes_) - used_) : 0;
  }
  using Print::write;
  size_t write(uint8_t value) override { return write(&value, 1); }
  size_t write(const uint8_t* bytes, size_t size) override {
    if (size > static_cast<size_t>(availableForWrite())) return 0;
    memcpy(bytes_ + used_, bytes, size);
    used_ += size;
    return size;
  }
  bool pump() {
    if (!tud_cdc_connected()) {
      used_ = 0;
      open_ = false;
      return false;
    }
    const bool opened = !open_;
    open_ = true;
    if (used_) {
      const size_t room = tud_cdc_write_available();
      const size_t sent = room ? tud_cdc_write(bytes_, used_ < room ? used_ : room) : 0;
      tud_cdc_write_flush();
      used_ -= sent;
      if (sent && used_) memmove(bytes_, bytes_ + sent, used_);
    }
    return opened;
  }
 private:
  uint8_t bytes_[1536];
  size_t used_ = 0;
  bool open_ = false;
};

inline GadgetConsole& atlasConsole() {
  static GadgetConsole console;
  return console;
}
#else
inline decltype((Serial)) atlasConsole() { return Serial; }
#endif
