#pragma once
#include "view_cases.h"

template<class Draw>
void pixelCases(Draw draw) {
  viewCases(draw);
  shell::State state;
  auto show = [&](shell::Page page) {
    state.page = page;
    draw(state,shell::PowerAction::none);
  };
  state.focused = true;
  show(shell::Page::input);
  state.contactForm.focused = true;
  for (auto field : {shell::ContactField::name, shell::ContactField::number, shell::ContactField::save}) {
    state.contactForm.field = field;
    show(shell::Page::contactForm);
  }
  state.compose.focused = true;
  for (auto field : {shell::ComposeField::recipient, shell::ComposeField::body, shell::ComposeField::send}) {
    state.compose.field = field;
    state.compose.mode = field == shell::ComposeField::recipient ? shell::ComposeMode::address
                                                                : shell::ComposeMode::writing;
    state.compose.focused = field != shell::ComposeField::send;
    show(shell::Page::composeMessage);
  }
  state.timeFocused = true;
  show(shell::Page::timeForm);
  state.timeFocused = false;
  state.timeField = shell::TimeField::apply;
  show(shell::Page::timeForm);
  draw(state,shell::PowerAction::sleep);

  // Exercise the strip over the same Home body, including identical battery
  // readings with and without the bolt. Do not use live radio data here.
  using shell::LinkState;
  using shell::ChargeState;
  auto& s = state.status;
  std::strcpy(s.time, "09:41");
  s.unreadMessages = true;
  s.cellular = s.wifi = s.bluetooth = LinkState::connected;
  auto status = [&](int bars, int percent, ChargeState charge) {
    s.signal = bars;
    s.battery = percent;
    s.charge = charge;
    s.lowBattery = percent >= 0 && percent <= power::lowBatteryPercent;
    show(shell::Page::home);
  };
  status(4, 78, ChargeState::charging);
  status(4, 78, ChargeState::idle);
  s.fixture = true;
  status(5, 100, ChargeState::full);
  s.fixture = s.unreadMessages = false;
  s.bluetooth = LinkState::off;
  status(0, 0, ChargeState::idle);
  status(1, 15, ChargeState::charging);
  status(2, 16, ChargeState::idle);
  s.wifi = LinkState::off;
  status(3, 9, ChargeState::idle);
  status(-1, 99, ChargeState::unavailable);
  s.cellular = LinkState::disconnected;
  status(5, 12, ChargeState::idle);  // stale signal must not draw bars
  s.cellular = LinkState::off;
  status(-1, -1, ChargeState::charging);

  // The live identity belongs to the overlay, independent of the open app.
  s.cellular = s.wifi = s.bluetooth = LinkState::connected;
  auto call = [&] { status(4, 78, ChargeState::idle); };
  auto& phone = state.phone;
  state.contactsResult = contacts::LoadResult::ready;
  auto& saved = state.contactBook.entries[0];
  state.contactBook.count = 1;
  // A national contact and its international caller ID must render the
  // same name and initials as an exact match in the reviewed call frames.
  std::strcpy(saved.number, "9876500123");
  std::strcpy(saved.name, "Mira Rao");
  state.contactBook.entries[1] = saved;
  state.contactBook.count = 2;  // Same-name duplicates from older firmware.
  phone.setRing();
  phone.updatePeer("+919876500123", false);
  call();
  phone.submitted(cellular::PhoneAction::answer, 1);
  call();
  phone.setActive();
  call();
  phone.setHeld();
  call();
  phone.submitted(cellular::PhoneAction::hangup, 2);
  call();
  phone.setEnded(false);
  state.contactBook.count = 1;
  phone.setDialing();
  phone.updatePeer("+1 202 555 0148", false);
  call();
  phone.setEnded(false);
  phone.setRing();
  call();
  phone.updatePeer("+12025550148", false);
  call();
  phone.updatePeer(nullptr, true);
  call();
  phone.submitted(cellular::PhoneAction::reject, 3);
  call();
  phone.setEnded(false);
  phone.setRing();
  std::strcpy(saved.name, "Alexandra Srinivasan");
  phone.updatePeer(saved.number, false);
  call();
  std::strcpy(saved.name, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdef");
  call();
  phone.updatePeer("+1234567890123456789", false);
  call();

  // Review all six faces using the same synthetic sleep status as the designs.
  shell::State power;
  power.page = shell::Page::sleeping;
  std::strcpy(power.status.time, "22:48");
  power.status.signal = 4;
  power.status.cellular = LinkState::connected;
  power.status.wifi = power.status.bluetooth = LinkState::off;
  power.status.battery = 78;
  power.status.charge = ChargeState::idle;
  using Face = shell::PowerFace;
  for (auto face : {Face::pip, Face::alpine, Face::orbit}) {
    power.powerFace = face;
    draw(power, shell::PowerAction::sleep);
    draw(power, shell::PowerAction::shutdown);
  }
}

template<class Canvas>
void primitives(Canvas& panel) {
  panel.fillScreen(65535);
  panel.setTextColor(0);
  panel.setCursor(-2,-1);
  panel.print(-12345);
  panel.print(' ');
  panel.print(uint8_t(98));
  panel.print("\r\nTest");
  panel.setCursor(235,30);
  panel.setTextSize(2);
  panel.write(176);
  panel.drawRect(-2,80,32,40,0);
  panel.fillRect(220,300,40,60,0);
  panel.drawFastHLine(-5,305,260,0);
  for (int r = 0; r <= 12; ++r) panel.fillCircle(20*r,140+12*r,r,0);
}
