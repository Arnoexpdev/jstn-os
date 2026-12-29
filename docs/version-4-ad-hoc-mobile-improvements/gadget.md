# Gadget · USB keyboard and trackpad

[Mobile features](README.md) · T-Deck Pro

Plug the T-Deck Pro into a trusted computer with a USB data cable.
[Swipe Home up or tap the down arrow](home.md), then open **Extras → Gadget**.
Wait for **USB ready** and tap **Start**.
Wait for **USB active** before typing. The host needs standard USB HID
support. A phone or tablet also needs USB host mode and a suitable cable
or adapter. A charger alone leaves the app waiting.

![Home and Gadget with no host, USB ready, active trackpad and selected Shift and Cmd](gadget.png)

These earlier previews show Home before Maps was added. They use the
shared 240 × 320 painter with synthetic status data.
Selecting the app, plugging in and restarting all leave forwarding off.
The host can see a keyboard and mouse even while stopped. Some mobile
hosts may hide their software keyboard when a USB keyboard is present.

## Controls

| Action | How |
| --- | --- |
| Type | Use the physical keys. Enter, Space and Backspace go to the host while active. Use a US host layout for matching punctuation. Hold physical Alt for the printed symbols or toggle the layer with Sym. |
| Shortcut | Tap one or more of **Shift**, **Ctrl**, **Alt**, **Cmd** for the next mapped key. Tap again to cancel. Cmd is the GUI/Windows key. The on-screen Alt sends host Alt. |
| Move | Slide on the large pad. Lift and reposition for another stroke. |
| Click | Tap the pad briefly or press **Left**. **Right** sends the secondary button. |
| Drag | Start on **Left**, slide onto the pad, then lift to release. |
| Scroll | Slide up or down on the right strip. The host controls natural scrolling. |
| Stop | Tap **Stop** to stay in Gadget or **Back** to return to Extras. While stopped, physical Backspace also returns to Extras. Back again returns Home. |

A touch belongs to the region where it began. A drag across Stop, Back
or the status bar stays a drag. A fresh status-bar press stops sharing
and opens the shade. Calls take priority. Start again after dismissing
an interruption, reconnecting USB or waking the host. No keyboard input
is recorded by Gadget. The host receives normal input in whichever
window has focus.

## Design and implementation

| Stage | Implementation and checks |
| --- | --- |
| Home and controls | The [shell](../../firmware/src/shell/shell.cpp) places Gadget under Extras on USB-capable products. The [painter](../../firmware/src/apps/gadget_view.h) shares touch geometry with the [app](../../firmware/src/apps/gadget_app.h). Only connection, activation and one-shot modifier state enter a display snapshot. |
| Input ownership | The [runtime](../../firmware/src/os/runtime.h) routes fresh key and touch events to the [foreground app](../../firmware/src/apps/gadget_runtime.h). It reuses the displayed-frame epoch used by calls and Power to reject stale touches. Ordinary typing and pointer motion do not request e-paper updates. |
| Keyboard | The [controller](../../firmware/src/apps/gadget.h) maps the keypad's translated values to USB HID usages. It tracks six simultaneous keys by physical code so changing the Alt/Sym layer before release cannot leave a key down. Host key repeat applies. Unmapped keys and additional presses above six are ignored. |
| Mouse | Single-contact relative motion, two counts per pixel, limited to ±127 per axis per report. A tap lasts at most 250 ms with a four-pixel movement allowance. The scroll strip sends one vertical wheel step per 12 pixels. Release coordinates are ignored. |
| USB | The [ESP adapter](../../firmware/src/platform/gadget_usb.h) registers Arduino's keyboard and mouse descriptors before USB startup. Each report has a 6 ms send timeout. The [console](../../firmware/src/platform/console.h) buffers up to 1,536 bytes and drains at most one CDC FIFO load per loop. A slow reader can lose diagnostics. There is no wait for a serial reader. |
| Recovery | Lost input, a failed send, a USB session change or loss of foreground stops forwarding. A key held for 10 seconds or button held without updates for 5 seconds also stops it. Clear the controller and attempt both release reports. Only neutral reports may retry. Reconnection never replays typed keys or movement. |

## Build and recovery

Use [t-deck-pro-maps or t-deck-pro-keyboard-wake](../../firmware/products/t-deck-pro/profiles.ini)
with the existing board and records table. Both replace USB Serial/JTAG
with TinyUSB CDC and HID. Choose the Maps profile for GPS and offline
microSD support. The other 18 profiles retain their USB settings. The [Espressif USB device guide](https://docs.espressif.com/projects/esp-usb/en/latest/esp32s3/usb_device.html)
covers the shared PHY and composite devices. The OS may assign a different
serial port. Hardware USB JTAG is unavailable while Gadget firmware runs.
Use the ROM download mode for recovery if the application port is unavailable.

## Verification

Run the native tests with the [project setup](../native-tests.md) and
`ctest --test-dir build/native -R gadget --output-on-failure`.
The [controller tests](../../tools/native/gadget_test.cpp) cover key
rollover, layer changes, tap, drag, wheel, shortcut and failure handling.
[Geometry checks](../../tools/native/gadget_geometry_test.cpp) exercise
all 76,800 starting pixels. [Runtime replay](../../tools/native/gadget_runtime.h)
covers delayed display acknowledgement, Back, Stop, calls, shade, lost
events, attachment and reconnect. The [serial test](../../tools/native/gadget_console_test.cpp)
simulates a stalled reader, partial drains and disconnect.

### Hands-on review

Use an empty text editor on a trusted host. Try mixed letters, Backspace,
Alt digits, Sym punctuation and modified letters. Check pointer direction,
lift and reposition, both buttons, dragging from Left and scrolling.
Stop with a key held. Verify normal local typing in Notes. Unplug and
reconnect during an active session and confirm that Start is required again.
Review e-paper feedback, sleep and wake, and a phone in USB host mode
separately. A successful enumeration alone cannot establish gesture quality.
