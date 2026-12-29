# Wi-Fi on the T-Deck Pro

[Mobile features](README.md) · Experimental Maps firmware

Go to **Settings → Wi-Fi & Bluetooth → Wi-Fi**. Use the switch at the
top right to turn Wi-Fi on. The phone looks for 2.4 GHz networks as soon
as you turn it on here or open the page while it is on. The shade still
has the quick power switch. Bluetooth has its own control.

| Choose a network | Type the password | Manage a saved network |
| --- | --- | --- |
| ![Wi-Fi list with signal, connected, saved, secured and open networks](wifi.png) | ![Focused password field with eight masked characters and an insertion caret](wifi-password.png) | ![Saved network showing signal, security and three available actions](wifi-saved.png) |

The screenshots use the shared 240 × 320 painter and fictional networks.

## Join

- Tap a network or use **W/S** and **Enter**. The check marks the
  connection with an IP address. The dark row is the current selection.
  Signal icons use the last scan. Nearby saved networks come next, then
  other results by signal strength. Saved entries missing from the scan
  remain available at the end.
- Swipe up or down to change pages, or use the arrows when they appear.
  **Rescan** or **R** starts another scan. Up to 12 names fit across
  three pages. The next screen shows the full name if the list shortened it.
- For a new secured network, start typing immediately. Tap the field to
  position the cursor. **Backspace** removes the preceding character.
  **Caps** switches letter case. Hold **Alt** for numbers and printed
  punctuation, or use the keyboard's **Sym** lock. **Symbols** opens a
  touch grid for extra characters. Tap **Done** to close the grid.
- **Show** reveals only the current entry. **Hide**, a call, leaving the
  field or 12 seconds without typing hides it. Use **Hide** before putting
  the device down. An e-paper display can retain its last image.
- **Enter** or **Connect** submits 8–63 printable ASCII characters.
  **Cancel** discards the edit. A timed-out manual attempt keeps the
  newly typed entry masked for correction while you stay on this page.
  A failed attempt using a stored password never fills the editor.
- Open networks show an unencrypted-network warning before **Connect**.
  AtlasOS has no enterprise login or captive portal browser. A connection
  does not guarantee internet access. See [Chat and SIM data](chat.md#connect-the-phone).

| More characters | Retry | Confirm removal |
| --- | --- | --- |
| ![Touch grid for extra symbols](wifi-symbols.png) | ![Unsuccessful join with the new entry masked for correction](wifi-retry.png) | ![Forget dialog with Cancel selected](wifi-forget.png) |

## Saved networks

Select a saved personal network and choose **Change password** to enter
a replacement. The old entry stays intact until a successful connection
and save. Four successful manual joins are remembered, most recent first.
A fifth distinct join replaces the oldest. **Forget network → Forget**
removes the entry and disconnects it if active. **Cancel** is selected
by default. If a network changes between open and secured, check the
network identity before forgetting and joining again.

The existing device store holds Wi-Fi passwords **without encryption**.
This update keeps the same storage format and automatic reconnect policy.

## Implementation and checks

The [model](../../firmware/src/online/model.h) and [painter](../../firmware/src/online/wifi_view.h)
share [field and layout definitions](../../firmware/src/online/wifi.h).
The [Wi-Fi service helpers](../../firmware/src/online/wifi_service.h) handle
edits and combine saved names with signal readings. The [board binding](../../firmware/src/platform/internet.cpp)
owns the private draft, saved entries and radio operations. The other
firmware profiles retain their power-only controls.

Reproduce the [host tests and previews](../native-tests.md#chat-and-internet).
Physical keyboard modifiers, touch accuracy, e-paper refresh, joining,
reconnection after reboot and forget behavior still need a device trial.
