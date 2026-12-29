# Notification shade

[Mobile features](README.md) · T-Deck Pro

Tap the top bar to see the date, switch individual radios on or off, check
unread messages or open **Power**. Close the shade to continue where you
left off. See the [verification checklist](#verification).

![Rendered Home, open shade, radios off, Power, stopping and unknown date](notification-shade.png)

These 240 × 320 screens come from the shared painter using synthetic
readings. The [original mockups](notification-shade.svg) show the design.
Black highlighting shows keyboard focus. Switches label their state.

The [Chat build](chat.md) adds a separate **Mobile data** switch below
Cellular. Enable Cellular for SIM data. The previews show the three original switches.

## What changes

| Surface | Behavior |
| --- | --- |
| Status bar | Only `HH:MM` appears in the clock area. The envelope, signal, Wi-Fi, Bluetooth, battery and test-only DEMO indicators keep their positions. |
| Home | Tap the status bar for the shade. The arrows below the bar scroll the [Home list](home.md). |
| Shade header | The weekday and full date sit beside **Power**. They use the same network or manual clock as **Settings → Date & Time**. Missing readings display **Date unknown** or `--:--`. |
| Quick settings | Tap Wi-Fi, Bluetooth or Cellular to change that radio alone. Turning all three off takes three taps. |
| Notifications | A read-only count shows unread texts without names, numbers or message contents. An unavailable message store shows **Messages unavailable**. |

## Opening, closing and Power

- **Touch.** A new press anywhere in the top 32 pixels opens the shade
  from Home or an ordinary app. A downward pull starting there works on
  first contact. Lift before choosing a control. A held touch passing
  over a switch or Power during the redraw cannot activate it. Tap the bar
  again or tap **Close** to dismiss.
- **Keyboard.** Q opens the shade from Home. Start on Wi-Fi. W/S moves
  among Power, the three switches and Close. Enter activates the focused
  control. Backspace closes the shade. Letters keep their normal meaning
  while editing in an app.
- **Power.** The top-right button opens the existing [Power menu](../../firmware/README.md#power).
  Sleep and Shut down require a separate tap.
  Shutdown confirmation, battery and USB checks, busy handling and
  wake behavior stay in place. Back from Power returns to the shade
  with Power focused. Pressing P directly on Home still opens Power
  and returns directly to Home on Back.
- **Interruptions.** Closing the shade restores the underlying page,
  selection and draft. Finish editing a contact, date, text or changed note
  before sleeping or shutting down. Calls take priority. The shade is
  unavailable during calls, active diagnostic tests, confirmation prompts,
  Power, sleep and shutdown.

## Radio behavior

**Wi-Fi and Bluetooth** share the [Settings controls](../../firmware/src/settings/settings.cpp).
Each changes controller power independently. The reported state can differ
from the saved state on a failed change. An error appears above the unread
count. Connecting and pairing remain unavailable.

**Cellular** is shared with **Settings → Cellular**. The SMS preference
stays separate and survives switching off the modem.

| Cellular state | What the phone does |
| --- | --- |
| On | Allows [normal on-demand use](../../firmware/src/apps/telephony.h). A second line shows service, for example **Idle**, **Searching**, **No SIM** or **LTE 4/5**. Opening the shade alone never starts the modem. |
| Turning off | A call or active SMS transfer blocks the change. Otherwise the phone stops new requests and retries. **Stopping** remains until the [modem session](../../firmware/src/cellular/cellular.cpp) confirms shutdown. |
| Off | Calls, SMS transport, network sync, the cellular test and registered sleep cannot start the modem. Stored texts remain readable and the local clock keeps ticking. |
| Back on | Permitted services resume. Automatic time gets a fresh sync window. Manual time, SMS, Wi-Fi and Bluetooth choices stay intact. |

The [storage format](../legacy-blob-port.md) keeps the two-byte preferences
record intact. A separate one-byte `cell_power` value remembers the Cellular
switch across sleep and restart. Existing phones without this key default
to On. A failed read blocks cellular use. A failed save leaves the choice
unchanged and shows an error.

## Implementation

- The [status painter](../../firmware/src/shell/status_view.h) retains the
  240 × 32 strip. The [shade painter](../../firmware/src/shell/shade_view.h)
  reads the same calendar. A date correction with an unchanged minute
  refreshes the open shade without changing the clock pixels.
- The [shell](../../firmware/src/shell/shell.cpp) keeps the app active under
  the shade. Covered texts are excluded from `displayedMessages`, so the
  [panel worker](../../firmware/src/platform/panel_worker.cpp) cannot mark
  them read. The runtime refreshes the count even when the envelope stays
  visible. Touches from before a transition cannot trigger newly exposed
  controls until their frame completes.
- The [runtime](../../firmware/src/os/runtime.h) loads preferences before
  registration. The same permission gates [awake operation](../../firmware/src/main.cpp)
  and [sleep](../../firmware/src/os/power_coordinator.h).

### Touch geometry

All bounds are inclusive in the 240 × 320 mockups. Gaps are inactive.

| Control | X | Y |
| --- | --- | --- |
| Status bar | 0–239 | 0–31 |
| Power in the shade | 166–227 | 39–74 |
| Wi-Fi | 12–227 | 102–141 |
| Bluetooth | 12–227 | 148–187 |
| Cellular | 12–227 | 194–233 |
| Close | 12–227 | 284–315 |

## Host checks

Run the focused suite from the [native build](../native-tests.md).

```sh
ctest --test-dir build/native -R '^(shell|settings_contacts|telephony_policy|cellular|modem_controller|modem_clock|touch_protocol|touch_adapter|shell_harness_routes|shell_harness_input|shell_harness_clock|conversations|pixels|view_trace|power_coordinator)$' -j4 --output-on-failure
```

## Verification

Run the [native checks](../native-tests.md) for the shell, runtime, painting
and input dispatch. On a device, verify opening, scrolling, dismissal,
radio changes, unread indicators, Power and returning to the same application.
Check both keyboard and touch. Verify e-paper refreshes with a full and
a partially updated screen.
