# Scrolling Home

[Mobile features](README.md) · T-Deck Pro

The heading reads **Home** on all profiles. Six full-size rows fit on the
240 × 320 display. Messages, Contacts, Settings, Phone, Notes and
[Maps](../offline-maps.md) appear first. A range beside the heading shows
which rows are visible. The earlier Dice build below has **Extras** seventh.
The [Chat build](chat.md)
puts Chat seventh and Extras eighth.

| First six apps | After one upward swipe |
| --- | --- |
| ![Home shows Messages through Maps and a down arrow](home-first.png) | ![Home shows Contacts through Extras and an up arrow](home-last.png) |

These previews come from the shared monochrome painter with simulated status.

- Swipe up or tap the down arrow until **Extras** appears. Tap it to open it.
  Swipe down or tap the up arrow to reveal Messages again.
- Use W and S to move and Enter to open the highlighted app. From Messages,
  W wraps straight to Extras. Back keeps the selection and scroll position.

## Extras

![Extras with Dice selected, the first roll prompt and a five](extras.png)

**Dice** works offline. Open it, then tap the die or **Roll**. Enter and
Space also roll. Each turn shows the pips and number together. The roll
counter advances even when the same number comes up twice. Opening the
shade or taking a call keeps the current result. Reopening Dice starts
a fresh game. Nothing is saved to storage.

The Maps and keyboard-wake builds also offer **[Gadget](gadget.md)**.
Forwarding stays off until you tap Start. Back stops sharing and returns to
Extras with Gadget highlighted. Back again returns to the same Home row.

## How input reaches the screen

The [shell](../../firmware/src/shell/shell.cpp) keeps an absolute selection
and the index of the first visible app. The [painter](../../firmware/src/shell/paint.h)
and tap handling both count from that index. The rows keep their original
32-pixel height and 42-pixel spacing. Extras has 56-pixel rows with an
eight-pixel gap. Its child pages share the parent app generation.

On Home, a tap launches on release at the initial coordinates.
A movement over eight pixels cancels the tap. A predominantly vertical
movement of at least 24 pixels scrolls one row, at most once per contact.
This limits e-paper refreshes and avoids launching an app during a drag.
The [input queue](../../firmware/src/shell/input_dispatch.cpp) keeps the first
press and combines later moves. After scrolling, the [runtime](../../firmware/src/os/runtime.h)
blocks touches on the old row positions until the new frame completes.

The [die](../../firmware/src/apps/dice.h) rejects the four highest 32-bit
values before reducing a random word to 1–6. The [device binding](../../firmware/src/platform/runtime_binding.h)
uses `esp_random()`. The host uses `std::random_device`. The runtime waits
for the result frame before accepting another roll. The [painter](../../firmware/src/apps/dice_view.h)
reads the captured result, so repainting the screen never rolls the die.

## Verification

The [shell tests](../../firmware/tests/shell_test.cpp) check menu visibility,
touch bounds, wraparound, Back, all six results, repeats and rejected words.
[Runtime replay](../../tools/native/gadget_runtime.h) exercises both USB builds
through scrolling, stale taps, a lost move, a held finger, calls, Maps,
Dice, Gadget activation and release. The [frame fixtures](../../tools/native/view_cases.h)
include both menus, USB ready, the first roll prompt and six results.
