#pragma once

#include <stdint.h>
#include <string.h>

namespace gadget {

// Render only this state. Held keys and pointer history stay with the input owner.
struct View {
  bool supported = false;
  bool connected = false;
  bool active = false;
  uint8_t modifiers = 0;
};

constexpr int startY = 218, startHeight = 46;
constexpr int modifierY = 76, modifierHeight = 34, modifierPitch = 55, modifierWidth = 51;
constexpr int padY = 116, padHeight = 149, padWidth = 176, scrollX = 194;
constexpr int buttonY = 271, buttonHeight = 40, buttonWidth = 105, rightX = 123;
constexpr uint8_t shift = 2;
constexpr uint8_t modifierBits[] = {shift, 1, 4, 8};

inline bool inside(int value, int origin, int length) {
  return value >= origin && value < origin + length;
}

// USB HID keyboard page, US layout. The keypad has already applied Alt/Sym.
inline uint8_t usage(char value, uint8_t& mods) {
  if (value >= 'a' && value <= 'z') return 4 + value - 'a';
  if (value >= 'A' && value <= 'Z') {
    mods |= shift;
    return 4 + value - 'A';
  }
  if (value == '\n' || value == '\r') return 40;
  if (value == '\b') return 42;
  if (value == '\t') return 43;
  if (value == ' ') return 44;
  constexpr char plain[]   = "1234567890-=[]\\;'\x60,./";
  constexpr char shifted[] = "!@#$%^&*()_+{}|:\"~<>?";
  constexpr uint8_t codes[] = {30,31,32,33,34,35,36,37,38,39,45,46,47,48,49,51,52,53,54,55,56};
  static_assert(sizeof(plain) == sizeof(codes) + 1 && sizeof(plain) == sizeof(shifted), "US layout");
  for (unsigned i = 0; i < sizeof(codes); ++i) {
    if (value == plain[i]) return codes[i];
    if (value == shifted[i]) {
      mods |= shift;
      return codes[i];
    }
  }
  return 0;
}

struct KeyboardReport {
  uint8_t modifiers, reserved, keys[6];
};
struct MouseReport {
  uint8_t buttons;
  int8_t x, y, wheel, pan;
};
static_assert(sizeof(KeyboardReport) == 8 && sizeof(MouseReport) == 5, "HID report layout");

// send() must return promptly. An uncertain transfer cancels the session,
// retries only neutral reports and never resends a press or relative motion.
template<class Output>
class Controller {
 public:
  explicit Controller(Output& output) : output_(output) {}
  const View& view() const { return view_; }

  void poll(bool connected, uint32_t linkEpoch, uint64_t now) {
    if (!connected || linkEpoch != epoch_) {
      epoch_ = linkEpoch;
      view_.connected = false;
      stop();
    }
    view_.supported = true;
    if (pending_ && connected) release();
    view_.connected = connected && !pending_;
    if (!view_.active) return;
    // Lost releases must not leave the host repeating indefinitely.
    for (const auto& k : held_) {
      if (k.code && now - k.since >= 10000) {
        stop();
        return;
      }
    }
    if (buttons_ && now - lastTouch_ >= 5000) stop();
  }

  void start() {
    if (view_.connected && !pending_) view_.active = true;
  }

  void stop() {
    if (!view_.active) return;
    view_.active = false;
    view_.modifiers = 0;
    gesture_ = Gesture::none;
    buttons_ = 0;
    for (auto& k : held_) k = {};
    pending_ = true;
    if (view_.connected) release();
  }

  void key(uint8_t code, char value, bool down, uint64_t now) {
    if (!view_.active || !code) return;
    Held* free = nullptr;
    for (auto& k : held_) {
      if (k.code == code) {
        if (down) return;
        k = {};
        sendKeys();
        return;
      }
      if (!k.code && !free) free = &k;
    }
    if (!down || !free) return;
    uint8_t mods = view_.modifiers;
    const uint8_t id = usage(value, mods);
    if (!id) return;
    *free = {now, code, id, mods};
    view_.modifiers = 0;
    sendKeys();
  }

  void touch(int x, int y, bool down, bool first, uint64_t now) {
    if (!view_.active) return;
    lastTouch_ = now;
    if (!down) {
      // Release coordinates are unspecified. Only use the last active sample.
      if (gesture_ == Gesture::tap && now - began_ <= 250) mouse(1);
      if (buttons_) mouse(0);
      gesture_ = Gesture::none;
      return;
    }
    if (first) {
      if (buttons_) {
        stop();
        return;
      }
      gesture_ = Gesture::none;
      lastX_ = x;
      lastY_ = y;
      began_ = now;
      if (!inside(x, 12, 216)) return;
      if (inside(y, modifierY, modifierHeight)) {
        const int column = (x - 12) / modifierPitch;
        if ((x - 12) % modifierPitch < modifierWidth) view_.modifiers ^= modifierBits[column];
      } else if (inside(y, padY, padHeight)) {
        if (x < 12 + padWidth) gesture_ = Gesture::tap;
        if (x >= scrollX) gesture_ = Gesture::scroll;
      } else if (inside(y, buttonY, buttonHeight)) {
        if (x < 12 + buttonWidth) {
          gesture_ = Gesture::move;
          mouse(1);
        } else if (x >= rightX) mouse(2);
      }
      return;
    }
    int dx = x - lastX_, dy = y - lastY_;
    if (gesture_ == Gesture::scroll) {
      const int steps = dy / 12;
      if (steps) {
        lastY_ += steps * 12;
        mouse(0, 0, 0, -steps);
      }
      return;
    }
    if (gesture_ == Gesture::tap) {
      if (dx * dx + dy * dy <= 16) return;
      gesture_ = Gesture::move;
    }
    if (gesture_ != Gesture::move || (!dx && !dy)) return;
    lastX_ = x;
    lastY_ = y;
    mouse(buttons_, dx * 2, dy * 2);
  }

 private:
  enum class Gesture { none, tap, move, scroll };
  struct Held { uint64_t since; uint8_t code, id, mods; };
  Held held_[6]{};
  Output& output_;
  View view_;
  Gesture gesture_ = Gesture::none;
  uint64_t began_ = 0, lastTouch_ = 0;
  int lastX_ = 0, lastY_ = 0;
  uint32_t epoch_ = 0;
  uint8_t buttons_ = 0;
  bool pending_ = false;

  static int8_t delta(int value) {
    return value > 127 ? 127 : value < -127 ? -127 : static_cast<int8_t>(value);
  }
  void release() {
    const bool keysOk = output_.send(KeyboardReport{});
    const bool mouseOk = output_.send(MouseReport{});
    pending_ = !keysOk || !mouseOk;
    if (pending_) view_.connected = false;
  }
  void sendKeys() {
    KeyboardReport report{};
    unsigned count = 0;
    for (const auto& k : held_) {
      if (!k.code) continue;
      report.modifiers |= k.mods;
      if (!memchr(report.keys, k.id, count)) report.keys[count++] = k.id;
    }
    if (!output_.send(report)) stop();
  }
  void mouse(uint8_t buttons, int x = 0, int y = 0, int wheel = 0) {
    buttons_ = buttons;
    if (!output_.send(MouseReport{buttons, delta(x), delta(y), delta(wheel), 0})) stop();
  }
};
}  // namespace gadget
