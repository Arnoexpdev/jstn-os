#pragma once
#include "gadget_app.h"
#include "../shell/input_dispatch.h"
#include "../shell/shell.h"

namespace gadget {
inline bool foreground(const shell::State& s) {
  return shell::gadgetOpen(s) && !s.shade.open && !s.phone.controlsCall() &&
         s.powerAction == shell::PowerAction::none;
}

// Publish only connection and control state to the panel worker. Pointer
// reports and ordinary typing must never trigger an e-paper refresh.
template<class Output>
bool sync(shell::State& s, App<Output>& app, bool inputLost = false) {
  const bool visible = foreground(s);
  app.foreground(visible, inputLost);
  const View old = s.gadget;
  s.gadget = app.view();
  if (!visible) return false;
  if (inputLost || old.connected != s.gadget.connected || old.active != s.gadget.active) {
    s.phone.invalidateControls();
    return true;
  }
  return old.modifiers != s.gadget.modifiers;
}

template<class Output>
bool dispatch(shell::State& s, App<Output>& app, const shell::InputEvent& event) {
  const bool ready = s.phone.touchReady();
  Route action = Route::handled;
  if (event.type == shell::InputType::touch) {
    s.touchDown = event.active;
    if (s.touchAvailable)
      action = app.touch(event.x, event.y, event.active, event.firstTouch, event.timestampMs, ready);
  } else {
    action = app.key(event.code, event.value, event.active, event.timestampMs, ready);
  }

  if (action == Route::back) shell::key(s, '\b');
  if (action == Route::shade) shell::tap(s, event.x, event.y);
  const bool changed = sync(s, app);
  if (action != Route::handled) {
    s.phone.invalidateControls();
    return true;
  }
  return changed;
}
}  // namespace gadget
