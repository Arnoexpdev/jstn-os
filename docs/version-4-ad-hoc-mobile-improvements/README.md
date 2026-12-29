# Home, Settings and connectivity

[Chat and providers](chat.md) · [Wi-Fi](wifi.md) · [Scrolling Home](home.md) · [Notification shade](notification-shade.md)

[Maps](../offline-maps.md) occupies the sixth Home row. The Maps profile
adds Chat next. Swipe up or tap the down arrow to reach
[Extras](home.md#extras) at the end of Home. It contains **Dice** and,
on USB-enabled profiles, [Gadget](gadget.md).
The earlier captures below show the Settings and shade milestones.

The Home screen and six common Settings pages share a single calendar
clock. See the
[firmware controls](../../firmware/README.md#set-the-time) and
[Settings verification checklist](verification.md).

The [notification shade](notification-shade.md) holds the date and Power
button. Tap the top bar for quick access to Wi-Fi, Bluetooth, Cellular
and the unread count. See the [shade checks](notification-shade.md#verification).

The [original sketches](settings.svg) show the design. The preview below
comes from the actual shared painter at 240 × 320 with synthetic readings.
The last row shows a failed radio restore, a phone awaiting network time
and an unavailable modem.

![Rendered Home, all six Settings pages, manual entry and status examples](screens.png)

## What changes on the phone

Home lists **Messages, Contacts, Settings, Phone, Notes, Maps, Extras**.
Settings stays in the third position. Power opens from the shade or with P on Home.
System Statistics and Hardware Diagnostics now open from Settings. The
keyboard and touch targets on Home follow the six visible rows.

Each icon row opens a page. Switches live inside those pages so a tap on a
category never changes a setting.

| Settings page | Icon | What opens |
| --- | --- | --- |
| Cellular | Signal bars | SIM, registration, signal, call support, Cellular and SMS switches |
| Wi-Fi & Bluetooth | Radio waves | Separate Wi-Fi and Bluetooth power controls, actual state and saved choices |
| Battery | Battery outline | Charge and supply readings, Battery saver and its current state |
| Date & Time | Calendar and clock | Full local date, 24-hour time, source, automatic sync and manual editing |
| System Statistics | Bar chart | Current memory, storage, power, network and hardware readings |
| Hardware Diagnostics | Wrench | Touch test, Keyboard test, Input test and Cellular test |

Each Settings row has a 16 × 16 monochrome icon, a label and a chevron.
Selection inverts the row. Painting and touch share the same bounds.
Both lists start at y=77 with 32-pixel rows. Row starts are 42 pixels
apart on Home and 37 in Settings. The last Settings row ends at y=293,
leaving room for errors below it. Taps in the gaps do nothing.

- Tap a row or use W/S and Enter. Back or Backspace goes up one level with
  focus on the row just used. In an active text field, Backspace edits.
- From **Keyboard test**, Back returns to **Hardware Diagnostics**, then
  **Settings**, then **Home**.
- Settings stays active throughout its child pages. An incoming call
  can cover an edit without losing the form or selection.

## What Cellular means

**Cellular** replaces **Cellular Messages** on the menu. The page shows
the SIM, network, signal and call support separately from the saved
**SMS** preference. Enable **Cellular** and **SMS** to send and receive
texts. Saved texts remain readable with either switch off. With Cellular
enabled, [Phone, calls, the cellular test and automatic time](../../firmware/src/apps/telephony.h)
can each use the modem while SMS is off. The SMS switch uses the existing
[stored flag](../../firmware/src/settings/settings.cpp). Opening Cellular
reads the current state without starting the modem. **Hardware Diagnostics
→ Cellular test** runs the active check. Offline hosts label unavailable
hardware. Wi-Fi and Bluetooth control radio power. The
[Battery saver intervals](../../firmware/src/power/battery.cpp) are unchanged.

## One clock across AtlasOS

Home and every running app display the same 240 × 32 status strip. The
clock shows `HH:MM` or `--:--`. The shade shows the weekday and full date.
**Date & Time** shows the date, time and source. The unread envelope, DEMO label, signal, radios and
battery keep their positions. Shutdown artwork has no status strip.

| Event | Behavior |
| --- | --- |
| Boot or enable Automatic with Cellular on | Use the existing 60-second window to get carrier time while awake. Show **Waiting for network**. Keep any valid local reading advancing. |
| Receive a valid full carrier notice with Automatic on | Convert UTC and its signed offset together. Replace date and time in one update. Show **Network** and the supplied offset. Accept later valid updates while the modem is active. |
| Receive a partial or invalid notice | Ignore it. Keep the last good reading and source. A modem RTC reply alone cannot establish a fresh sync. |
| Window expires without a valid update | Release the time-only request. Show **No update**, retain the fallback or unknown values and let the user toggle Automatic off and on to retry. |
| Turn Automatic off | Keep the current local reading ticking. Show **Manual** if set. Ignore carrier updates until re-enabled. |
| Edit manually | Prefill known values. Let the user edit date and time separately, then Apply once. Validate before committing and switch Automatic off only on success. Back discards edits. |
| Sleep and wake | Advance across elapsed days using the existing monotonic timer. A cold restart clears the reading and enables Automatic again. Never restore an old clock as current. |

Enter digits with Alt or Sym. The editor inserts separators for
`DD/MM/YYYY` and `HH:MM`. Errors leave the draft intact. If the date is
unknown, you can set just the time. Carrier updates during editing can
advance the live clock without overwriting the draft. Applying a valid
manual edit takes precedence and hides the network offset.

A synced clock continues through loss of service. Polling, call durations
and input deadlines use monotonic time. Existing
[SMS record times](../messages.md) keep their UTC meaning. Missing message
and call timestamps stay unknown. The separate
history and time accuracy issue remains open.

## Implementation notes

- The [shell](../../firmware/src/shell/shell.cpp) keeps separate selections
  for Home, Settings, the current control and diagnostic tests. Opening a
  Settings page preserves the active app generation. The
  [entry handler](../../firmware/src/apps/entry.h) samples heap and storage
  on entry to Statistics. The [runtime](../../firmware/src/os/runtime.h)
  and [board code](../../firmware/src/main.cpp) refresh battery readings.
- The [decoder](../../firmware/src/cellular/modem_clock.cpp) previously
  discarded the date. Now the [controller](../../firmware/src/cellular/controller.cpp)
  passes UTC date, seconds and the signed offset to the runtime.
  The [clock service](../../firmware/src/time/time.cpp) applies the offset
  once, crossing midnight in either direction. The phone uses the
  existing carrier notification
  without a new connection or polling timer.
- The [status snapshot](../../firmware/src/shell/status.h) carries the date,
  time and source together. A date correction with an unchanged minute
  [triggers a repaint](../../firmware/src/shell/status.cpp).
  The [strip](../../firmware/src/shell/status_view.h) and
  [Settings](../../firmware/src/shell/settings_view.h) share that snapshot.
  The editor keeps its own draft until Apply. A failed validation leaves
  the current clock running.

## Acceptance checks for implementation

| Check | Expected result |
| --- | --- |
| Key and touch routes | Visit each Home and Settings entry available in the selected profile. Confirm that returning restores focus. Check the touch areas for Phone, Notes, Contacts, Messages and Power. |
| Statistics and controls | Reopening Statistics takes a new sample. Unavailable readings and save failures remain visible. A failed radio save restores the previous state where possible. Existing preferences survive restart. |
| Cellular policy | Viewing the summary leaves registration unchanged. With Cellular on and SMS off, the time window, Phone and the cellular test work independently. Release registration when no service needs the modem. |
| Carrier conversion | `+CTZV: +22,26/12/16,20:40:59` gives **17 Dec 2026 02:10:59**. `+CTZV: -14,26/12/16,01:30:00,1` gives **15 Dec 2026 22:00:00** using the existing quarter-hour offsets. |
| Clock edges | Check 31 Dec → 1 Jan, 29 Feb 2028, invalid 29 Feb 2027, invalid offsets, timezone-only notices, long sleep, no SIM, timeout, retry and manual override. Test a date correction with identical time. |
| Display | Verify the longest labels, selected icons, unread + DEMO + 100% charging, incoming calls, unknown date and midnight on the 240 × 320 renderer. Verify full and partial refreshes and no stale body after sync. |

Hardware review should cover touch and keyboard navigation, e-paper
legibility and ghosting, sleep, signal recovery and a comparison with a
trusted local clock. See the [shade checks](notification-shade.md#verification).
