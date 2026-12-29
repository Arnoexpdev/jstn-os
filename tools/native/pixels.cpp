#include "headless/fixture_storage.h"
#include "framebuffer.h"
#include "pixel_cases.h"
#include <iostream>
#include <stdexcept>

void check(bool ok) {
  if (!ok) throw std::runtime_error("Framebuffer contract failed");
}

int main() {
  fixture::failReads(false);
  raster::Framebuffer canvas(240,320,800,480), scaled(480,640,600,960);
  const shell::Capabilities mode{240,320,"e-paper",false,false};
  shell::FrameRequest frame;
  auto emit = [&] {
    const auto& data = canvas.pixels();
    std::cout.write(reinterpret_cast<const char*>(data.data()),data.size());
  };
  pixelCases([&](const shell::State& state, shell::PowerAction action) {
    ++frame.id;
    frame.terminal = action;
    frame.full = frame.id % 2;
    auto result = canvas.render(state,frame,mode);
    check(result.complete && result.id == frame.id && scaled.render(state,frame,mode).complete);
    for (int y = 0; y < 640; ++y)
      for (int x = 0; x < 480; ++x)
        check(scaled.black(x,y) == canvas.black(x/2,y/2));
    emit();
  });
  check(canvas.viewport().left == 220 && scaled.viewport().top == 80);
  check(scaled.nativeWidth() == 600 && scaled.nativeHeight() == 960);
  int x = 300, y = 480;
  check(scaled.toReference(x,y) && x == 120 && y == 160);
  x = y = 0;
  check(!canvas.toReference(x,y) && !scaled.toReference(x,y));
  primitives(canvas);
  emit();
  shell::State state;
  frame.terminal = shell::PowerAction::none;
  frame.full = true;
  check(canvas.render(state,frame,mode).complete);
  const auto before = canvas.pixels();
  state.status.unreadMessages = true;
  state.page = shell::Page::input;
  frame.full = false;
  frame.statusOnly = true;
  check(canvas.render(state,frame,mode).complete);
  const auto partial = canvas.pixels();
  check(before != partial && std::equal(before.begin()+32*30,before.end(),partial.begin()+32*30));
  check(canvas.render(state,frame,mode).complete && partial == canvas.pixels());
  frame.full = true;
  check(canvas.render(state,frame,mode).complete && partial != canvas.pixels());
  check(std::equal(partial.begin(),partial.begin()+32*30,canvas.pixels().begin()));

  // A status-only refresh must clear a previous charge symbol, low indicator
  // and unread envelope without disturbing the body or leaving stale digits.
  frame.full = false;
  const auto body = canvas.pixels();
  raster::Framebuffer fresh(240,320,800,480);
  auto whole = frame;
  whole.full = true;
  whole.statusOnly = false;
  for (int pct = 100; pct >= -1; --pct) {
    state.battery.percent = pct;
    state.unreadCount = pct > 15 ? 1 : 0;
    for (auto charge : {power::Charge::charging, power::Charge::idle,
                        power::Charge::full, power::Charge::unknown}) {
      state.battery.charge = charge;
      shell::updateStatus(state, 0);
      check(canvas.render(state,frame,mode).complete && fresh.render(state,whole,mode).complete);
      check(canvas.pixels() == fresh.pixels());
      check(std::equal(body.begin()+32*30,body.end(),canvas.pixels().begin()+32*30));
      check(canvas.black(216,7) == (charge == power::Charge::charging));
      check(canvas.black(61,9) == (pct > 15));
      check(canvas.black(198,8) == (pct >= 0 && pct <= 15));
      if (charge != power::Charge::charging && pct >= 0) {
        check(canvas.black(204,11) == (pct > 0));
        check(canvas.black(222,11) == (pct == 100));
      }
    }
  }
  // A corrected calendar date changes only the open shade, never the clock strip.
  std::vector<uint8_t> previousShade;
  for (unsigned day = 28; day <= 29; ++day) {
    const auto old = canvas.pixels();
    check(clocksvc::setNetworkTime(state.clock, {2028, 2, uint8_t(day)}, 0, 0, 0));
    check(shell::updateStatus(state, 0));
    check(canvas.render(state,frame,mode).complete && fresh.render(state,whole,mode).complete);
    check(canvas.pixels() == fresh.pixels());
    if (day == 29) check(canvas.pixels() == old);
    check(std::equal(old.begin()+32*30,old.end(),canvas.pixels().begin()+32*30));
    state.shade.open = true;
    check(fresh.render(state,whole,mode).complete);
    check(previousShade != fresh.pixels());
    check(std::equal(fresh.pixels().begin(),fresh.pixels().begin()+32*30,canvas.pixels().begin()));
    previousShade = fresh.pixels();
    state.shade.open = false;
  }
  // A redraw keeps the artwork. Only the status strip responds to an SMS.
  // Shutdown must ignore even a foreground call and an unread message.
  using Face = shell::PowerFace;
  for (auto face : {Face::pip, Face::alpine, Face::orbit}) {
    shell::State sleeping;
    sleeping.page = shell::Page::sleeping;
    sleeping.powerFace = face;
    whole.terminal = shell::PowerAction::sleep;
    check(canvas.render(sleeping,whole,mode).complete);
    const auto original = canvas.pixels();
    sleeping.status.unreadMessages = true;
    check(canvas.render(sleeping,frame,mode).complete && canvas.black(61,9));
    check(std::equal(original.begin()+32*30,original.end(),canvas.pixels().begin()+32*30));
    whole.terminal = shell::PowerAction::none;
    check(fresh.render(sleeping,whole,mode).complete && fresh.pixels() == canvas.pixels());
    sleeping.phone.setRing();
    sleeping.phone.updatePeer("+1 202 555 0148", false);
    check(fresh.render(sleeping,whole,mode).complete && fresh.pixels() != canvas.pixels());
    whole.terminal = shell::PowerAction::shutdown;
    shell::State clean;
    clean.powerFace = face;
    check(fresh.render(sleeping,whole,mode).complete && canvas.render(clean,whole,mode).complete);
    check(fresh.pixels() == canvas.pixels());
  }
  raster::Framebuffer invalid(240,320,0,0);
  auto error = invalid.render(state,frame,mode);
  check(!error.complete && error.id == frame.id);
}
