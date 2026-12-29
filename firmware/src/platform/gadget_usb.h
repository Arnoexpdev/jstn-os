#pragma once
#include <USB.h>
#include <USBHIDKeyboard.h>
#include <USBHIDMouse.h>
#include <atomic>
#include "device/usbd.h"
#if ARDUINO_USB_MODE || !ARDUINO_USB_CDC_ON_BOOT
#error "Gadget requires TinyUSB CDC at startup"
#endif
#include "../apps/gadget.h"

namespace gadget {
// Instantiate once before starting TinyUSB so both standard reports are
// registered with the same HID interface. USB lifecycle belongs to the product.
class EspHid {
 public:
  void begin() {
    hid_.begin();
    USB.onEvent([](void*, esp_event_base_t, int32_t, void*) { ++generation(); });
  }
  void poll(Controller<EspHid>& app, uint64_t now) {
    observed_ = generation().load();
    app.poll(tud_ready(), observed_, now);
  }
  bool send(const KeyboardReport& r) {
    static_assert(sizeof(r) == sizeof(hid_keyboard_report_t), "Keyboard descriptor mismatch");
    return report(HID_REPORT_ID_KEYBOARD, &r, sizeof(r));
  }
  bool send(const MouseReport& r) {
    static_assert(sizeof(r) == sizeof(hid_mouse_report_t), "Mouse descriptor mismatch");
    return report(HID_REPORT_ID_MOUSE, &r, sizeof(r));
  }
 private:
  USBHIDKeyboard keyboard_;
  USBHIDMouse mouse_;
  USBHID hid_;
  uint32_t observed_ = 0;
  static std::atomic<uint32_t>& generation() {
    static std::atomic<uint32_t> value{0};
    return value;
  }
  bool report(uint8_t id, const void* data, size_t length) {
    // Reject a changed connection even between two events in a single tick.
    return generation().load() == observed_ && tud_ready() && hid_.ready() &&
           hid_.SendReport(id, data, length, 6);
  }
};
}  // namespace gadget
