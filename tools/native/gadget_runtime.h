#pragma once
// Execute the real shared tick with synthetic USB, FIFO and display edges.
static void checkGadgetRuntime() {
  auto shown = [] { state.phone.presented(state.phone.controlsEpoch()); };
  auto key = [](char value, bool down) {
    inputDispatcher.pushKey(now64, 11, value, down, 0, state.phone.controlsEpoch());
    loop();
  };
  auto touch = [](int x, int y, bool down) {
    inputDispatcher.pushTouch(now64, x, y, down, 0, state.phone.displayedEpoch());
    loop();
  };
  auto tap = [&](int x, int y) {
    touch(x, y, true);
    touch(0, 0, false);
  };
  auto start = [&] {
    shown();
    tap(120, 235);
    assert(state.gadget.active);
    shown();
  };

  assert(state.gadget.supported && !state.gadget.active && !state.gadget.connected);
  // A queued swipe on the very first frame must keep its press, then
  // reject a tap aimed at the old sixth row while the panel is busy.
  auto queue = [](int y, bool down) {
    inputDispatcher.pushTouch(now64, 100, y, down, 0, state.phone.displayedEpoch());
  };
  queue(280, true);
  queue(120, true);
  queue(0, false);
  queue(300, true);
  queue(0, false);
  loop();
  assert(state.page == shell::Page::home && state.homeFirst == 1);
  assert(!state.phone.touchReady() && !state.homePress.pending);
  shown();
  tap(shell::homeUpX, shell::homeArrowY);
  assert(!state.homeFirst && state.selection == shell::messagesApp);
  shown();
  touch(100, 300, true);
  assert(state.homePress.pending);
  now64 += 2500;
  inputDispatcher.pushTouch(now64 - 2500, 100, 180, true, 0, state.phone.displayedEpoch());
  queue(0, false);
  loop();
  assert(!state.homePress.pending && state.page == shell::Page::home && !state.homeFirst);
  tap(100, 300);
  assert(state.selection == shell::mapsApp && state.page == shell::Page::app);
  key('\b', true);
  assert(state.page == shell::Page::home);
  key('s', true);
  shown();
  key('s', true);
  shown();
  key('w', true);
  assert(state.selection == shell::extrasApp);
  key('\n', true);
  assert(state.page == shell::Page::app && !shell::gadgetOpen(state));
  tap(100, 95);  // Old Home frame.
  assert(state.page == shell::Page::app);
  shown();
  tap(100, 95);
  assert(state.page == shell::Page::dice && !state.dice.rolls);
  tap(120, 150);  // No roll before the first Dice frame.
  assert(!state.dice.rolls);
  shown();
  touch(120, 150, true);
  assert(state.dice.rolls == 1 && state.dice.face >= 1 && state.dice.face <= 6);
  const auto first = state.dice.face;
  shown();
  // Dropping a move can clear touchDown, but cannot turn the same finger into a roll.
  now64 += 2500;
  inputDispatcher.pushTouch(now64 - 2500, 120, 150, true, 0, state.phone.displayedEpoch());
  loop();
  assert(!state.touchDown);
  touch(125, 145, true);
  touch(0, 0, false);
  assert(state.dice.rolls == 1 && state.dice.face == first);
  key('\n', true);
  key('\n', false);
  key(' ', true);
  tap(120, 270);
  assert(state.dice.rolls == 2 && !state.phone.touchReady());
  shown();
  tap(120, 270);
  assert(state.dice.rolls == 3 && gadgetOutput.keys.empty() && gadgetOutput.mouse.empty());
  state.phone.setRing();
  loop();
  shown();
  tap(120, 150);
  state.phone.setEnded(true);
  loop();
  assert(state.dice.rolls == 3 && state.page == shell::Page::dice);
  shown();
  tap(20, 48);
  tap(120, 150);  // A stale die tap must not open Gadget.
  assert(state.page == shell::Page::app && !state.extraSelection);
  shown();
  key('s', true);
  key('\n', true);
  assert(shell::gadgetOpen(state));
  shown();
  tap(120, 235);
  assert(!state.gadget.active);
  gadgetOutput.connected = true;
  loop();
  tap(120, 235);  // still showing the offline page
  assert(!state.gadget.active);
  shown();
  touch(120, 235, true);
  key('\n', true);  // still showing Start
  shown();
  touch(80, 200, true);
  touch(0, 0, false);
  assert(state.gadget.active && gadgetOutput.keys.empty() && gadgetOutput.mouse.empty());

  framePending = false;
  key('\b', true);
  assert(gadgetOutput.keys.back().keys[0] == 42 && shell::gadgetOpen(state));
  key('\b', false);
  touch(70, 140, true);
  touch(95, 150, true);
  touch(0, 0, false);
  assert(!framePending && gadgetOutput.mouse.size() == 1);
  assert(gadgetOutput.mouse.back().x == 50 && gadgetOutput.mouse.back().y == 20);

  key('a', true);
  tap(40, 12);
  assert(state.shade.open && !state.gadget.active && !gadgetOutput.keys.back().keys[0]);
  shown();
  key('\b', true);
  assert(!state.shade.open && !state.gadget.active);
  start();
  touch(50, 290, true);
  assert(gadgetOutput.mouse.back().buttons == 1);
  state.phone.setRing();
  loop();
  assert(!state.gadget.active && !gadgetOutput.mouse.back().buttons);
  state.phone.setEnded(true);
  touch(0, 0, false);
  start();

  key('c', true);
  gadgetOutput.connected = false;
  loop();
  assert(!state.gadget.active && !state.gadget.connected);
  ++gadgetOutput.epoch;
  gadgetOutput.connected = true;
  loop();
  assert(!state.gadget.active && !gadgetOutput.keys.back().keys[0]);
  start();
  const auto before = gadgetOutput.keys.size();
  for (unsigned i = 0; i <= shell::InputDispatcher::capacity; ++i)
    inputDispatcher.pushKey(now64, 1, 'q', true, 0, state.phone.controlsEpoch());
  loop();
  loop();
  assert(!state.gadget.active && gadgetOutput.keys.size() == before + 1);
  assert(!gadgetOutput.keys.back().keys[0]);

  start();
  key('z', true);
  now64 += 2500;
  const auto count = gadgetOutput.keys.size();
  inputDispatcher.pushKey(now64 - 2500, 11, 'z', false, 0, state.phone.controlsEpoch());
  inputDispatcher.pushKey(now64, 12, 'x', true, 0, state.phone.controlsEpoch());
  loop();
  assert(!state.gadget.active && !gadgetOutput.keys.back().keys[0]);
  assert(gadgetOutput.keys.size() == count + 1);
  start();
  tap(20, 48);
  assert(!state.gadget.active && state.page == shell::Page::app && state.extraSelection == 1);
  shown();
  tap(80, shell::firstRowY + shell::extraPitch);
  assert(shell::gadgetOpen(state) && !state.gadget.active);
  shown();
  key('\b', true);
  assert(state.page == shell::Page::app && state.extraSelection == 1);
  shown();
  key('\b', true);
  assert(state.page == shell::Page::home && state.selection == shell::extrasApp && state.homeFirst == 1);
}
