# Jstn OS firmware for the T-Deck Pro

See the [project license](../LICENSE) and [firmware distribution review](../THIRD_PARTY_NOTICES.md#t-deck-pro-firmware).
Keep locally built firmware private while the SDK source requirements remain unresolved.

The [product/board guide](../docs/product-bindings.md) documents the T-Deck Pro
profile include and canonical pin header. The experimental `t-deck-pro-maps`
profile inherits keyboard wake and Gadget, adding GPS, QSPI PSRAM and
read-only map access on microSD.

Home lists Messages, Contacts, Settings, Phone, Notes,
[Maps](../docs/offline-maps.md) and [Extras](#extras).
The Maps firmware adds [Chat](../docs/version-4-ad-hoc-mobile-improvements/chat.md)
between Maps and Extras when its internet service starts.
Swipe up on the list or tap the down arrow to reveal the last rows.
Swipe down or tap the up arrow to return. W/S scrolls
with the highlight and wraps at the ends. Enter launches the selected app.
Back keeps the same position. The [range beside the title](../docs/version-4-ad-hoc-mobile-improvements/home.md) shows which six
apps are visible. See the [Maps design](../docs/offline-maps-design.md)
for storage and board bindings.
Tap the [status bar](#status-bar) for the date, quick settings and Power.
[Settings](../docs/version-4-ad-hoc-mobile-improvements/README.md) opens six
common pages with monochrome icons. The Maps build adds **AI**. System Statistics and Hardware Diagnostics
are now inside Settings. Contacts can list, create, edit and delete local records.
[Messages](#messages) keeps one conversation per exact address and shows
saved contacts by name. System Statistics shows
memory, storage, power, network, and hardware information.

Touch an app or use W/S to select it and Enter to open it. Backspace or the
on-screen Back returns one level. In the input test, tap the field or press
Enter to focus it. Within the field, Backspace deletes a character and
Enter leaves the field. Hold Alt for the printed digits and symbols, or
use Sym to toggle that layer. The mic/0 key (code 34) types `0` with Alt
held or Sym enabled.

In **Settings**, tap an icon row or use W/S and Enter. A row opens its
page. Back returns to the selected row. Choose **Wi-Fi & Bluetooth** for
radio power, **Battery** for Battery saver or **Cellular** for SIM, network,
signal, call support, the Cellular switch and the separate SMS preference.
Viewing the page reads existing status. Cellular defaults to On, allowing
the phone to use the modem on demand. SMS, Wi-Fi, Bluetooth and Battery
saver default to Off. Changes persist after restart. Radio power and
saved choices are shown separately. A failed save attempts to restore the
previous radio state. An unreadable record uses defaults and shows an error
until a successful change.

On the experimental Maps build, **Wi-Fi & Bluetooth → Wi-Fi** opens
[network settings](../docs/version-4-ad-hoc-mobile-improvements/wifi.md).
Turn Wi-Fi on there, select a secured network and start typing. Tap
**Show** to check the entry and **Connect** to join. The quick switch
remains in the shade. This build also adds **Cellular → Mobile data**. Data defaults to Off.
Under **AI → Provider**, select OpenAI or Google Gemini, then import that
provider's key over trusted USB. Chat also lets you switch at the top of
the screen. Each provider has independent usage and history. Keys,
saved Wi-Fi passwords and history are unencrypted. See the
[setup, limits and device checklist](../docs/version-4-ad-hoc-mobile-improvements/chat.md)
before sending a request. Use **Home → Chat → History** to resume or delete
one of five recent conversations for the selected provider.

See [Set the time](#set-the-time) for automatic sync and manual entry.

Battery saver checks the battery every 10 seconds instead of 2.5 seconds
while awake. Power reads the battery immediately on entry. The effect
changes polling frequency. Battery runtime measurements are pending.

**Settings → System Statistics** takes a fresh read-only snapshot each time it opens.
Internal heap shows free and total bytes in the ESP32-S3's internal heap that
supports byte access. Shared NVS storage shows free and total entries in the
default NVS partition used for local records and preferences. One record can
consume several entries. A failed reading shows **Unavailable**. Touch
**Back** or press Backspace to leave the screen. The USB trace records the raw
probe values and the formatted readings for comparison.
[ESP-IDF heap API](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-reference/system/mem_alloc.html)
· [ESP-IDF NVS API](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-reference/storage/nvs_flash.html)

The same screen shows battery level, charging, rounded gauge voltage, radio
state, modem and SIM state, signal, and touch and keyboard availability. Motion
readings, microSD and haptics show **Unavailable** in this firmware.

**Contacts** shows an empty message when the local store has no entries and
an error if it fails to load. Tap **New** or press N to start a contact.
Tap the Name and Phone number fields and type with the physical keyboard.
Hold Alt for the printed digits or for the leading plus on Alt+O.
With the keyboard only, W/S moves between fields and Save, and Enter focuses
a field or chooses Save. Enter leaves a focused field and moves the selection
down. Contact details show the saved name. Choose **Edit** (E) to view or
change the number, **Message** (M) to start an SMS, or **Delete** (D).
Confirm deletion from the next screen, or use Cancel or Back.
A failed save keeps the draft open. A failed delete keeps the contact visible.
**Number already saved** means another contact uses the same number.
Correct the number and save again, or go back to the existing entry.
You can rename a contact without changing its number. Contacts recognizes
the same Indian number with or without a `0`, `91`, `+91` or `0091` prefix.
Older duplicates stay in Contacts until you edit or delete them yourself.
In the calling builds, open a saved contact and tap **Call** or press C.
The Phone screen shows the contact name and dials the saved number if
cellular is registered. If it is still connecting, wait and press Enter
to dial. Typing a digit switches to manual dialing with a fresh number.

## Extras

From Messages on Home, press W then Enter to open **Extras**. Press Enter
again for **Dice**. Tap the die or **Roll**, or press Enter or Space. Each
roll shows one six-sided die, its value and the roll number. The count
starts over when you reopen Dice. Back returns to the selected Extras row.
See the [screen previews](../docs/version-4-ad-hoc-mobile-improvements/home.md#extras).

## Gadget

On the keyboard-wake and Maps profiles, use a USB data cable to a trusted
computer or USB host phone. Open **Extras → Gadget** and tap **Start**
once USB is ready. Type on the physical keyboard. Tap a
modifier for the next key. Slide to move, tap to click, drag from **Left**,
or use the right strip to scroll. Physical Backspace edits on the host.
Tap **Stop** or **Back** to release the host input. See the
[controls, USB setup and tests](../docs/version-4-ad-hoc-mobile-improvements/gadget.md).

On this profile the USB device advertises CDC serial plus keyboard and
mouse at boot. Recheck the serial port after reset. A 115200 baud monitor
can receive diagnostics. Application input forwarding always starts off.

## Messages

Open **Messages** for four conversations per page, most recent first.
A star and count such as `*2` mean two unread texts. Use W/S and Enter or
tap a row. Matching saved contacts appear by name throughout Messages.
Unsaved numbers and message content can still be visible during a demo.

- Read from the first unread text, or the latest if all are read.
  Incoming texts sit on the left and your replies on the right. W/S moves
  through texts. Tap a text or press Enter for details. Use W/S or the
  footer to page through a long body. J jumps to the first unread text.
- Press R or tap **Reply**. To start from the inbox, press N or tap **New**,
  enter the number and press Enter. **Contacts → Message** (M) uses the
  same lookup. An existing conversation opens before writing.
- Type one GSM SMS. Enter selects **Send** and a second Enter sends it.
  Tapping **Send** submits immediately. Back or Cancel asks before discarding
  a nonempty draft. New arrivals leave the editor in place. A failed send
  keeps the text. An uncertain result requires confirmation before retrying.
  Sent means the network accepted the text. Delivery remains unknown.
- On LittleFS builds, an unread text clears once the full bubble or final
  details page has appeared and the read flag has saved. For one text,
  open its details and press D or tap **Delete**. Cancel is selected first.
  Choose Delete and confirm. Removing the last text removes that thread.

Browsing works with SMS off. Enable both switches in **Settings → Cellular**
to send and receive supported texts. SMS defaults to Off. LittleFS profiles
including `t-deck-pro-keyboard-wake` hold up to 256 messages. Legacy
`t-deck-pro` holds 12 without persisted unread flags or interactive deletion.
Full storage blocks new sends. The built-in font uses `?` for unsupported
characters. See [Messages behavior and limits](../docs/messages.md) and
[profile-specific sleep behavior](#sleep-with-sms-enabled).

## Input diagnostics

Open **Settings → Hardware Diagnostics**. In Touch test, a small map marks
the position of the last touch and labels
its coordinates and release state. In Keyboard test, the last physical
event shows its key name or code, including Enter, and whether it was
pressed or released. Backspace or the top-left Back closes each test.

With Cellular enabled, **Hardware Diagnostics → Cellular test** powers
up the A7682E and refreshes SIM
readiness, LTE registration, and signal about every five seconds after
initialization. The SIM line can show Absent, Locked, Unreadable, or Ready.
Signal is available once LTE is registered and the modem has a valid CSQ
reading. The shell clears the reading if registration is lost or becomes
unknown. Leaving the test releases its registration request. SMS, Phone, a
call or automatic time may still need the modem. If Power is opened
while the modem is stopping, wait a few seconds before retrying Sleep
or Shut down. Cellular diagnostics issue modem identity, SIM
and network status, signal, and power-down commands.
[LilyGO modem example](https://github.com/Xinyuan-LilyGO/T-Deck-Pro/blob/02b3e82a64926a1d9f907f3b5538a40d1e48795c/examples/A7682E/test_AT/test_AT.ino)
· [SIMCom A7682E](https://www.simcom.com/product/A7682E.html)

## Status bar

Tap the top 32 pixels from Home or an app to open the [notification shade](#notification-shade).
Status changes refresh just the strip unless the page also shows the changed
reading. Page changes get a full refresh. A full refresh follows at most
five partial updates.

- The clock shows HH:MM or `--:--` when unknown. The envelope appears
  when there is unread SMS. Test fixtures retain the DEMO label.
- Cellular uses zero to five ascending bars. Five dots show zero signal.
  An X above the dots means no service. A question mark means the modem
  is registered with unknown strength. A slash means off and a dash means
  the cellular state is unavailable.
- Wi-Fi and Bluetooth icons show controller power. A slash means off and
  a question mark means unavailable. Bluetooth power does not indicate pairing.
  With Chat enabled, an X marks Wi-Fi without an IP connection. The LTE
  indicator appears for an active mobile data session.
- The battery fill follows the measured percentage. The bolt appears only
  during active charging and disappears when idle or full, even with USB
  connected. White digits on black indicate 15% or less. An unknown level
  shows `--%` and can still show the bolt if charging is known.

## Notification shade

Tap the bar or pull down from it. The panel opens on first contact.
Lift your finger before choosing an action. The date comes from
[Date & Time](#set-the-time). The unread count reveals no sender or text.
Tap **Close** or the bar to return to the same app. From Home, Q opens
the shade. Use W/S and Enter to choose a control, or Backspace to close.

Wi-Fi and Bluetooth change radio power separately. **Cellular** allows
on-demand modem operation. **Idle** means no service currently needs it.
Turning it off stops calls, SMS transport, cellular time updates and mobile
data. On the Maps build the shade also has a separate **Mobile data** switch.
The saved data choice survives turning Cellular off.
Wait for **Stopping** to finish. The saved SMS choice, old texts and
running clock remain intact. Turn Cellular back on to resume normal
service. With Automatic enabled this also retries date and time sync.
See the [screens and controls](../docs/version-4-ad-hoc-mobile-improvements/notification-shade.md).

## Power

Open **Power** beside the date in the shade or press P on Home. Back
returns to the shade or to Home respectively. The menu shows
the measured battery percentage, the power source, and charging state. The
low-battery label appears at 15% or lower. With USB unplugged, tap **Sleep**
to enter ESP32-S3 light sleep. Press **Enter**, then **Space** within four
seconds to wake to Home.
Tap **Shut down** and confirm to request battery-only cutoff. The Power
panel asks you to unplug USB before either action. Reconnect USB to start
after shutdown.

Each sleep or confirmed shutdown that reaches the display picks one of
three [faces](../docs/presentation.md#sleep-and-shutdown-faces) at random.
Pip is a small robot, Alpine shows a cabin by a lake, and Orbit shows a
ringed planet or an eclipse. The same face can appear twice. It stays
fixed through redraws. Sleep retains the status strip above the wake keys.
Shutdown shows only the artwork, power state and USB restart instructions.
There is no saved theme or setting to change.

The e-paper screen can retain its last frame when the board loses power.
Check for input response and a fresh Home startup after USB is reconnected.
USB Serial/JTAG stopped responding during the connected sleep test.
[Espressif USB Serial/JTAG limitations](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-guides/usb-serial-jtag-console.html#limitations)

The battery percentage and voltage come from the BQ27220. Supply and
charge phase come from the BQ25896. The cutoff command uses the BQ25896
battery switch and preserves the charger’s other settings. The Power panel
and the status bar share the same battery readings.
[TI BQ27220 reference](https://www.ti.com/lit/ug/sluubd4a/sluubd4a.pdf)
· [TI BQ25896 datasheet](https://www.ti.com/lit/ds/symlink/bq25896.pdf)

## Build profiles

Follow the [build instructions for macOS and Linux](../README.md#build-for-the-t-deck-pro)
from the repository root. The example explicitly selects `t-deck-pro-maps`.
Omitting `-e` selects the basic profile set in [platformio.ini](platformio.ini).

| Profile | Features | Flash layout |
| --- | --- | --- |
| `t-deck-pro-maps` | Maps, GPS, keyboard wake, USB Gadget, Wi-Fi and Chat | [Records layout](partitions/records.csv) with a 512 KiB `atlasdata` partition |
| `t-deck-pro` | Basic board build | Arduino `default_16MB.csv` from the [board definition](boards/jstn-os-t-deck-pro.json) |

To build the basic profile after setup, run this from the same terminal.

```sh
.venv/bin/python -m platformio run -d firmware -e t-deck-pro
```

Each profile has its own `firmware/.pio/build/<profile>/` directory.
Keep the app (`firmware.bin`), debug symbols (`firmware.elf`), bootloader
and partition table from the same build together locally. Changing the
build profile on your computer leaves the board's flash layout unchanged.
Read the [hardware precautions](../README.md#before-using-hardware) before
installing an app built for a different layout.

## Sleep with SMS enabled

The keyboard-wake and Maps targets keep servicing the modem during
battery sleep when both **Cellular** and **SMS** are on. Sleep can start
between modem transactions even without service, during reconnect
backoff or while a future inbox check is scheduled. Registration retries
and inbox scans continue on timer wakes. Searching can use extra power.
Calls and SMS need network service. An incoming call
shows **Accept** (Enter) and **Decline** (Backspace). A newly saved SMS
shows an envelope in the shared status bar until unread messages are
read or deleted. The phone can return to Sleep after at
least five seconds if idle.
Periodic call-list checks (every two seconds) and an inbox scan (every
30 seconds when the modem is idle) recover indications missed in light
sleep. USB reconnection and ordinary modem traffic leave the sleeping
screen in place. Device reachability and battery draw require measurement.

With SMS off, the modem shuts down before sleep.
**Enter → Space** wakes the phone in either setting.

The keypad controller queues matrix events only and consumes queued
input before arming. The screen stays asleep after a single key.
A key other than Enter or Space cancels the sequence. Releases and
repeats from a held key are ignored. On the standby profiles, moving the
finger that selected Sleep does not cancel entry. A fresh press during
the display update cancels it even with SMS off. A call takes priority.

The [keypad recovery check](../docs/keyboard.md#recovery) runs while
awake and between sleep intervals. If recovery fails, the phone returns
to Power and retries the keypad automatically. Retry Sleep once the
keypad works. A stuck interrupt can fall back to half-second polling.
Repeated sleep rejections return to Power with **Sleep unavailable**.

For a battery sleep test, reconnect the USB serial monitor after the
screen returns. The firmware buffers the most recent sleep summary in
RAM for the monitor. The summary includes modem stopped state,
firmware result, ESP sleep status and wake cause, completed and rejected
sleep intervals, call state and elapsed milliseconds. Result 0 means the
key sequence, 1 means a call or newly saved SMS, 2 means USB recovery on
profiles that support it, 3 means sleep failed and 4 means keypad loss.
The USB Gadget profiles also report boot reset reason, wake count,
key-event count and cellular readiness when a monitor connects.
If the device resets during
the sleep call and RTC memory survives, the report instead includes the
reset reason.

## Registered standby trial

The `t-deck-pro-standby-trial` target adds modem RI and RX as processor
wake sources to the same cellular standby service. It uses the storage
layout of `t-deck-pro-littlefs`. On battery, turn on **Settings → Cellular → SMS**, wait for registration, then select **Sleep**. The trial
keeps the modem powered and registered, with DTR held in its awake state.
It arms RI and modem UART RX as wake inputs along with the keypad. An
incoming call can open the Phone overlay after wake, while an SMS is saved
to the inbox before the unread indicator is displayed. The trial can
return to sleep after the SMS when there is no call, input or storage error.

The modem can draw more power in this mode. Battery drain, RI polarity
and call/SMS wake on the board are pending verification.

## Set the time

Open **Settings → Date & Time**. Automatic starts on after each cold
restart. A full carrier notice sets local date and time together. The
page shows the source and network offset. Without another modem user,
the phone tries for 60 seconds while awake. **No update** leaves a valid
clock running. Turn Automatic off and on to try again. SMS can stay off.
The modem requires Cellular to be enabled. Switching Cellular off blocks
automatic updates even after restart.

For manual entry, choose **Edit date & time**. Tap a field or press Enter
to focus it. Type DDMMYYYY and HHMM in 24-hour time using Alt or Sym.
The phone adds separators. Typing the first digit replaces a prefilled
value. Backspace deletes while focused. Enter finishes a field. Tap Apply
or select it and press Enter. Use the on-screen Back button to cancel.
Time alone is accepted while the date is unknown. A successful Apply
turns Automatic off until re-enabled or restarted. The clock advances
through [light sleep](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-reference/system/esp_timer.html#esp-timer-during-the-light-sleep).

## Check modem clock decoding

The [native CMake/CTest build](../docs/native-tests.md) runs all 18 original host suites and the suspend suite
with their sanitizer modes on Linux and macOS. The direct GCC recipes below are
the Linux reference; the clock recipe's `-no-pie` linker flag is Linux-only.

From the repository root:

```bash
mkdir -p .pio
g++ -std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined -no-pie \
  firmware/src/cellular/modem_clock.cpp firmware/tests/modem_clock_test.cpp \
  -o .pio/modem-clock-test
.pio/modem-clock-test
```

## Check the shell

```bash
mkdir -p .pio
g++ -std=c++11 -Wall -Wextra -Werror \
  firmware/src/shell/{shell,statistics,status}.cpp firmware/src/time/time.cpp \
  firmware/src/power/battery.cpp firmware/src/cellular/cellular.cpp \
  firmware/src/cellular/phone_state.cpp \
  firmware/src/messages/sms_pdu.cpp firmware/tests/shell_test.cpp -o .pio/shell-test
.pio/shell-test
g++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/tests/fakes \
  firmware/src/platform/nvs_store.cpp firmware/tests/storage_test.cpp -o .pio/storage-test
.pio/storage-test
g++ -std=c++11 -Wall -Wextra -Werror firmware/src/shell/shell.cpp \
  firmware/src/power/battery.cpp firmware/src/radio/radio.cpp \
  firmware/src/time/time.cpp firmware/src/cellular/phone_state.cpp \
  firmware/src/messages/sms_pdu.cpp firmware/tests/power_test.cpp -o .pio/power-test
.pio/power-test
g++ -std=c++11 -Wall -Wextra -Werror firmware/src/shell/{shell,contact_actions}.cpp \
  firmware/src/power/battery.cpp firmware/src/settings/settings.cpp \
  firmware/src/time/time.cpp firmware/src/cellular/phone_state.cpp \
  firmware/src/contacts/{contacts,codec}.cpp firmware/src/messages/{history,codec,sms_pdu}.cpp \
  firmware/tests/settings_contacts_test.cpp -o .pio/settings-contacts-test
.pio/settings-contacts-test
g++ -std=c++11 -Wall -Wextra -Werror firmware/src/cellular/cellular.cpp \
  firmware/tests/cellular_test.cpp -o .pio/cellular-test
.pio/cellular-test
g++ -std=c++11 -Wall -Wextra -Werror -fsanitize=undefined,bounds \
  firmware/src/messages/{history,codec,sms_pdu,sms_service}.cpp \
  firmware/src/time/time.cpp \
  firmware/src/shell/shell.cpp firmware/src/cellular/phone_state.cpp \
  firmware/tests/sms_test.cpp -o .pio/sms-test
.pio/sms-test
g++ -std=c++11 -Wall -Wextra -Werror -fsanitize=undefined,bounds \
  -Ifirmware/src firmware/src/shell/input_dispatch.cpp \
  firmware/tests/input_dispatch_test.cpp -o .pio/input-dispatch-test
UBSAN_OPTIONS=halt_on_error=1 .pio/input-dispatch-test
```

The shell test covers routes, focus, input events, manual clock entry and
rollover, live service snapshots on Home and in apps, Statistics formatting
and exit with unavailable readings, and starting Home when an optional probe
fails. The storage test exercises the adapter against a fake NVS API to check
missing values, read and capacity errors, and failed writes and commits.
The power test covers battery decoding and the low-battery boundary,
confirmation before shutdown, and radio success, failure and readback.
The storage-backed shell test uses an in-memory storage fake for
preference restore and write failure, contact validation and limits,
failed edits and deletes, Contacts navigation, and SMS history round
trips, limits, and write failures. The cellular test covers modem probe
timeout, SIM states, LTE registration loss, missing signal, and shutdown.

## Notes

Open **Notes** and tap **New** or press `n`. Type a title, press Enter,
type the body, then press Enter to select **Save** and Enter again to save.
You can also tap **Save** directly. Tap **+ Line** for a line break.

- Select a title with W/S and Enter or tap it. The list shows five notes per
  page. Use Prev and Next when more notes are available.
- Use **Edit** (`e`) to change the title or body. Tap in a field to position
  the cursor. Backspace removes the character before it.
- Tap **Back** to leave the editor. From the keyboard, advance to Save with
  Enter and press Backspace. Confirm to discard changes or cancel to resume.
- Use **Delete** (`d`) and confirm with Enter or the Delete button.
  Back cancels the confirmation.

Notes saves up to ten local notes, subject to available storage. Each needs a
title of up to 30 printable ASCII characters. The optional body holds up to
320 characters in ten lines of 32. Explicit line breaks use part of this space.
Save before exiting or switching off. See [Notes storage](../docs/notes.md).

## Foreground app lifecycle

The shell opens the seven Home entries through the same transition
for keyboard and touch. Each open or close advances an in-memory 32-bit
generation. Child pages keep their parent's generation. Home keeps the
selected app, while Extras, Notes, Contacts and Messages reset their list selection on
entry. Contact and time edits, compose drafts and input focus follow
the existing Back rules. An active SMS send still prevents Back from
closing its composer. The UI applies the send result only when the
composer still owns the generation captured at submission. The messaging
service continues to own the send and its history record.

## Bounded input dispatch

The cooperative loop routes keyboard and touch reads through a fixed
16-entry `InputDispatcher` ring buffer with no heap allocation. Consecutive
active touch moves at the queue tail coalesce in-place while preserving
press and release edges. Each `loop()` tick drains at most 8 queued events
and stops early for pending contact, time, note, SMS delete or send actions.
Events older than 2,000 ms (above the 1.246 s worst-case full e-paper
frame from `002-07`) expire cleanly, and any saturation or expiry sets a
per-source resync flag so held key or touch state is cleared rather than
stuck pressed. `Wire` remains single-owner in the cooperative `loop()`
task; any future concurrent task accessing `Wire` must serialize access.

## Bench verification

Before any device write, confirm the target, preserve a private recovery
copy and check that the app fits the active partition layout.
On USB serial at 115200 baud, the Home firmware reports its build ID,
controller initialization, displayed route, focus and text length.

To rebuild the display and input diagnostic image, run
`.venv/bin/python -m platformio run -d firmware -e t-deck-pro-input-probe`.
This target shows four corner circles and a center target, performs two
full refreshes, and reports key and touch events over USB.

The separate `t-deck-pro-bench-fixtures` target adds demo status values, a
simulated modem startup failure, and an NVS fixture. The first boot saves
`atlas001/bench_fixture` if missing. Later boots compare the saved bytes and
report the result on USB serial. The normal Home build leaves this key alone.

The `t-deck-pro-power-bench` target reports the real battery measurements and
checks the same NVS fixture. USB serial commands `w`/`W` and `b`/`B`
enable/disable the Wi-Fi station interface and BLE controller respectively.
`x` and `y` simulate a failed enable request and report the observed state;
`p` prints the current battery reading, the last battery-only sample, and
the number of keyboard wakes observed during this boot. The normal Home
build restores the saved radio choices.

The `t-deck-pro-settings-bench` target adds two sample contacts under
`atlas001/demo_contacts`, logs battery poll intervals, and opens Settings
with a simulated Wi-Fi change failure. After startup, the switches operate
normally.
The `t-deck-pro-contacts-bench` target uses `atlas001/bench_contacts` for its
sample book. **Message** on a sample contact opens the composer with its
name and disables sending from that draft. The regular build reads
`atlas001/contacts_v1` for Contacts and
`atlas001/preferences` for Settings. The sample book is isolated from
the regular book. The versioned contact blob stores a count, the next ID
and validated records. Edits write one candidate blob before replacing
the in-memory book.

The SMS history API uses `atlas001/sms_v1`. The versioned blob holds up to 12
records in insertion order, with printable addresses up to 20 characters,
UTF-8 message bodies up to 320 bytes, an optional Unix timestamp, direction,
and status. An incoming record is Received. Outgoing records allow Queued,
Sent, Failed, and Uncertain. The Messages service will decide when to use
each status. A full history rejects new records and retains existing ones.
Version 2 stores an incoming modem message identity for deduplication. The
loader reads earlier records and the next successful write uses version 2.

The `t-deck-pro-sms-bench` target uses the isolated `atlas001/sms_bench`
history and starts with two synthetic entries. The bench only arms the
modem with an explicitly authorized peer. During an authorized run it can
submit one test message and save new deliveries matching that peer. It
retains modem copies and never resends automatically. USB logs contain
result codes and counts. The tested SMS path uses single-part PDU messages.
The bench turns the modem off during light sleep and powers it back up
when the device wakes if it was armed. A re-registration after the wake
re-arms the scheduled inbox scan, and delivery identities already in the
history are never saved twice. It restores the initial modem SMS settings
at the end of the test. [SIMCom A76XX AT commands, chapter 9](https://df.mchobby.be/HAT-GSM-4G-A7682E/A76XX_Series_AT_Command_Manual_V1_04.pdf#page=199)

The NVS adapter opens the existing partition in read-only mode for reads
and distinguishes a missing namespace or key from a failed read. Writes
return success only if NVS accepts the blob and commits the change.
The adapter leaves unrelated namespaces and the partition layout alone.
[ESP-IDF 4.4.6 NVS API](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-reference/storage/nvs_flash.html)

## Jstn OS 002 structured diagnostics

The regular build identifies the 002 metrics checkpoint as
`Jstn OS 002 Metrics checkpoint 1`. Structured USB records use
monotonic `uptime_ms`, severity, component, event and a numeric detail.
For example, the boot detail is the SDK reset reason. Input activity appears
only when building with `-DATLAS_DIAGNOSTICS_DEBUG`, and its detail records
press (1) or release (0). Key codes and typed characters are omitted from the
regular serial output. Named bench environments retain their legacy console
format and timeout behavior. Their input diagnostics can show fixture key data.

The cooperative loop owns the 16-entry log. Producers enqueue in task
context without allocating, printing or writing flash. The USB drain
attempts at most one record per 50 ms with zero USB CDC TX wait. It leaves
a pending record queued when the sink lacks capacity. When the ring fills,
it drops new events and reports cumulative `dropped` and `queue_peak` on
the next drained record. Legacy regular-console lines also use the zero
TX wait and can be incomplete when the host is slow. Structured records
carry counts once USB can accept a whole line. Buffered logs are volatile
at reset and power loss.

Run the focused host regression from the Git root.

```bash
atlas_log_test_dir=$(mktemp -d)
g++ -std=c++11 -Wall -Wextra -Werror -fsanitize=undefined,bounds \
  -Ifirmware/src firmware/src/diagnostics/log.cpp firmware/tests/log_test.cpp \
  -o "$atlas_log_test_dir/log-test"
UBSAN_OPTIONS=halt_on_error=1 "$atlas_log_test_dir/log-test"
g++ -std=c++11 -Wall -Wextra -Werror -fsanitize=undefined,bounds \
  -Ifirmware/src firmware/src/diagnostics/crash_report.cpp \
  firmware/tests/crash_report_test.cpp -o "$atlas_log_test_dir/crash-report-test"
UBSAN_OPTIONS=halt_on_error=1 "$atlas_log_test_dir/crash-report-test"
```

## Jstn OS 002 crash recovery

The regular firmware checks the SDK crash slot once at boot. A single
bounded `crash` USB line waits for transmit capacity in the main loop.
The line gives the boot reset reason, recovery state, dump size, retrieval
time in microseconds, and the stored 16-hex-character ELF prefix if the
capture is valid. A prefix match compares the dump against the running
image. Use the complete archived ELF SHA-256 and matching build artifacts
when decoding. The reset reason describes this boot. A retained dump can
come from an earlier boot or a different image.

The regular partition table reserves one 64 KiB `coredump` slot at
`0xFF0000`. The pinned SDK writes an ELF dump with CRC32 and overwrites
the slot when a subsequent panic writes another dump. Boot inspection
leaves the slot intact. A blank slot, corrupt capture, and inaccessible
partition have distinct outcomes. An interrupted panic write or a reset
without a completed panic handler can leave missing or stale evidence.
The SDK can capture 16 bytes of numeric context from the last completed
render in addition to its own task snapshots. The context is best-effort
if a crash interrupts its update. It is available in the private dump
with the matching ELF and excluded from the serial summary. Adding
`ATLAS_DISABLE_CRASH_DIAGNOSTICS` to a regular build disables the
application inspection and breadcrumb while retaining basic reset logging.

The partition has no encrypted flag in the default layout. Restrict
physical/debug access and store any authorized raw readback in an
owner-only directory outside Git. Raw dumps and decoder output can
contain task memory. Share only sanitized results.
[ESP-IDF 4.4.6 core dump guide](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-guides/core_dump.html)

For the owner-authorized board check, build the isolated crash bench and
save its exact ELF, map, firmware image, partition table, and hashes.
Keep cellular off and use disposable bench data. The bench waits for the
complete LF-terminated USB command `ATLAS CRASH FIXTURE` after Home boots.
It refuses the command when inspection finds anything other than a blank
slot. After an approved fault, verify a panic reset, a valid recovery
summary, and a matching prefix. Decode the approved private readback
against the bench ELF and check the fixture call stack. Restore the
regular firmware and verify that the same serial input leaves it running.
The host crash-report test covers malformed identities, missing reports,
provenance formatting and buffer limits.

## Jstn OS 002 PSRAM qualification probes

The opt-in builds run the normal Home application and emit
`PSRAM_CONFIG` and `PSRAM_TEST` lines over USB. They use the regular project
partition layout. The QSPI and OPI probes select `qio_qspi` and `qio_opi`
respectively and define `BOARD_HAS_PSRAM`. The board under test detected
8 MiB and passed the pattern check in QSPI mode. The OPI comparison
exposed zero external heap despite `psramFound()` reporting true. Require
SDK initialization, nonzero external heap, and verified memory access
as evidence of usable PSRAM. [LilyGO revision-specific board manifest](https://raw.githubusercontent.com/Xinyuan-LilyGO/T-Deck-Pro/02b3e82a64926a1d9f907f3b5538a40d1e48795c/boards/T-Deck-Pro.json)

```bash
PLATFORMIO_CORE_DIR="$PWD/.pio/core" PLATFORMIO_SETTING_ENABLE_TELEMETRY=no \
  .venv/bin/python -m platformio run -d firmware \
  -e t-deck-pro-psram-disabled-probe -e t-deck-pro-psram-qspi-probe -e t-deck-pro-psram-opi-probe
```

Each case uses a temporary 64 KiB buffer and two write/read patterns. It
releases that buffer before starting the next case. The cases cover
preferred external allocation with internal fallback, simulated external
allocation failure, simulated exhaustion of both paths, and an internal DMA
capability check. The time covers CPU writes and reads in one boot.
The probe reports the selected memory and whether the patterns matched.

On the pinned ESP-IDF 4.4.6 stack, keep DMA buffers and descriptors,
cache-off and ISR-accessed data, and task stacks in internal RAM. The
probe checks allocation capability and does not transfer data through
a peripheral. PSRAM initialization is opt-in through the probe
environments. Apply an allocation policy to
individual app buffers only after measuring them. [Espressif external RAM restrictions](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-guides/external-ram.html#restrictions)

## Jstn OS 002 runtime measurements

`t-deck-pro-metrics` runs the regular app with periodic USB metrics.
The regular build reports the same metrics when System Statistics is
opened. Statistics shows the internal heap, last sampled NVS capacity,
and the configured PSRAM heap. The app still uses the default internal
memory configuration in this checkpoint.

```bash
PLATFORMIO_CORE_DIR="$PWD/.pio/core" PLATFORMIO_SETTING_ENABLE_TELEMETRY=no \
  .venv/bin/python -m platformio run -d firmware -e t-deck-pro-metrics
```

Read the USB port at 115200 baud. Each `perf` line carries its device
uptime in milliseconds. The device reports at most one line per 50 ms
and only writes when the USB sink has room for the entire line. Periodic
reports start about four seconds after the preceding report finishes.
Each line is sampled as it is written. Timing counters are cumulative
within one boot. Take differences of bucket counts between reports to
compare phases.

| Field | Measurement |
| --- | --- |
| `home_us` | Monotonic timer through the first completed Home render. Does not include time before the ESP timer starts. |
| `reset`, `wake`, `wakes` | SDK reset cause, last reported sleep wake cause, and the number of returns from the sleep helper. A failed sleep can also return with an undefined wake cause. |
| `app_bytes`, `slot_bytes` | Running image size and app partition capacity. |
| `internal_free`, `internal_min`, `largest` | Current internal free heap, SDK aggregate of region low-water marks, and current largest allocatable block. Byte units. |
| `psram`, `psram_free`, `psram_total` | External heap availability and byte counts for the active build configuration. |
| `stack_min`, `collect_us` | Minimum free loop-task stack since boot in bytes, and sampled time to collect heap and stack measurements in microseconds. |
| `key_read`, `touch_read` | Time inside successful polling reads. The keypad and touch hardware arrival times are outside this measurement. |
| `modem_poll`, `modem_gap` | Time inside the modem poll and elapsed time between starts of successive polls while cellular is requested. |
| `full_frame`, `partial_frame` | Time until the synchronous render returns, grouped by the actual frame type selected by the display adapter. |
| `input_frame` | Time from the earliest UI-changing input read in a loop iteration to the return of its first render. This is a software proxy for frame completion, without optical timing. |
| `storage_read`, `storage_write` | Contacts load or NVS-capacity query, and the Contacts save/delete operation including validation. NVS capacity remains the last sample taken on entry to Statistics. |

Histogram buckets have exclusive lower bounds and inclusive upper bounds
of 100, 1,000, 10,000, 20,000, 100,000, 500,000, 1,000,000, and
3,000,000 µs, plus an overflow bucket. A zero-sample timing reports
`us=na`. Heap low-water and stack semantics come from the pinned SDK.
[ESP-IDF heap allocation](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-reference/system/mem_alloc.html)
· [ESP-IDF FreeRTOS stack measurements](https://docs.espressif.com/projects/esp-idf/en/v4.4.6/esp32s3/api-reference/system/freertos.html)

For the baseline, capture boot and idle Home, Statistics and Contacts
entry, then Keyboard test with e-paper redraws. Run approved Cellular
Diagnostics separately and compare service gaps while the display updates.
Record reset cause, enabled radios, power source, sample counts and the app
SHA-256. When checking a physical cold boot or battery wake, retain the
previous phase's capture before power cycling. The run log stores actual
results and the task records evidence that still needs hardware.

## Jstn OS 002 display worker

The normal shell submits frame generations to a single FreeRTOS panel owner.
The owner keeps the only GxEPD2 framebuffer. It takes a private copy of the
latest pending view, including message history and feedback text. Routine
submissions can replace a pending routine frame. A replacement keeps any
full refresh or body redraw required by the superseded frame. Page changes
and the five-partial refresh limit still trigger a full refresh.

Sleep and shutdown submit a dedicated full frame, which stays queued until
the worker takes it. The main loop continues acquiring input and polling
cellular while waiting. Shell input is discarded during the terminal frame
so it cannot change the pending power action. The worker powers off the
panel controller and acknowledges the matching generation before the main
loop may enter battery-only sleep or request battery cutoff. The shutdown
frame omits the status bar and all app and caller data. A BUSY failure
or an expired 60-second terminal request aborts the power action. A late
completion cannot authorize a later power action. A BUSY failure forces a
panel reset and full refresh on the next submission.

Regular USB diagnostics report `display id=...` with `result`, `full`,
`queue_us` (submission to render start), `frame_us` (render start to result),
`busy_max_us` (longest BUSY callback wait in the frame), and `stack_min`
(worker stack high-water mark in bytes). BUSY results distinguish timeout,
no observed active-low BUSY, and terminal deadline. The 10-second per-wait
limit follows the pinned driver. These are controller-side observations.
Compare frame results with visible updates on the board. The existing
`inputFrame` metric uses the first captured input retained by coalescing.
The existing modem metrics still run in the main loop.

The panel is currently the only active client on this SPI bus. Setup holds
SD and LoRa chip selects high. Source inspection of the pinned GxEPD2
driver shows that its SPI transactions end before its BUSY awaits.
Measure chip-select and clock timing on the board before enabling SD
coexistence. The worker owns the panel across the frame, including BUSY
waits, while the driver leases the bus for individual transfers.

From the Jstn OS Git root, run the snapshot and completion host check.

```bash
atlas_render_test_dir=$(mktemp -d)
g++ -std=c++11 -Wall -Wextra -Werror -fsanitize=undefined,bounds \
  firmware/tests/render_queue_test.cpp -o "$atlas_render_test_dir/render-test"
UBSAN_OPTIONS=halt_on_error=1 "$atlas_render_test_dir/render-test"
```

For the owner-authorized board session, compare full and partial refreshes
while typing and tapping and while the modem is active in an approved
setup. Record input-to-frame timing, UART poll gaps, visible ghosting,
BUSY and SPI chip-select timing, and worker stack minimum. Exercise
battery sleep, key wake, shutdown, USB recovery, and an isolated BUSY
timeout. Confirm that timeout leaves the device awake and powered, and
that the next valid full update recovers.

## Jstn OS 002 storage probe

Build the isolated `t-deck-pro-storage-probe` environment. It uses the regular partition
table and the 002-11 panel worker. It keeps cellular disabled and skips
Arduino's startup NVS initialization, which can otherwise erase NVS
after certain initialization errors. The probe inspects raw flash
and reads raw SD sectors. It has no filesystem mount, format, or
media-write command. Its build adapts only the pinned Arduino SD source
used by this probe, clearing the SPI ACMD41 voltage-window bit while
keeping the high-capacity flag. The build writes the adapted source
under the environment's build directory. The regular firmware and the
installed SDK keep their original source.
[Espressif SD SPI argument issue](https://github.com/espressif/arduino-esp32/issues/12764)

After an authorized app-only upload to the verified `app0` slot, open
the 115200 baud serial console. Send one command at a time.

| Command | Observation |
| --- | --- |
| `?` | Command list |
| `p` | Active partition labels, offsets, sizes, and counts of programmed 512-byte blocks in NVS and the internal filesystem region. Output contains no raw data. |
| `i` | Card interface initialization, capacity in sectors, and elapsed time |
| `r` | Up to 128 individual sector reads with concurrent full and partial panel refresh requests. Stops at the first read failure. |
| `c` | Check the card's CMD0 idle response at 125 kHz and 400 kHz while no card session is open |
| `f` | Request a full panel refresh independently of SD |
| `q` | Stop the read burst and release the card interface |

Use disposable media for the hardware session. Record `p` before
evaluating filesystem choices. With the slot empty, run `i`, `r`, and
`f`. With approved disposable media inserted, run `i` and `r` and
compare the panel results with the empty-slot run. During a separate
read burst remove the card, verify that reads stop and the panel
continues, then reinsert, initialize, and repeat. Restore the regular
firmware after the probe session under the approved upload scope.

The SD and panel drivers take the same Arduino SPI transaction mutex.
SD release also takes that mutex because the pinned SD driver releases
its card without taking the lock. Logs report SD operation latency,
BUSY level at the beginning and end of each read, panel wait duration,
and minimum internal free heap. Operation latency includes mutex
contention and SD retries. For bus-occupancy evidence, capture SCK,
display CS, SD CS and BUSY with a logic analyzer. Confirm mutually
exclusive chip selects and locate SD clocks within the panel BUSY
interval. Compare current with the card absent, present idle, and
reading if a meter is available.

## Jstn OS 002 bounded record store

The record store adds single-owner contact and
SMS collections. Each mutation validates and streams the previous
generation into a staging file. On success it synchronizes the staged
file and atomically renames it over the committed generation. Reads use
the committed path. A checksummed, versioned header and checksummed
records distinguish damaged data from an empty collection. Deletion
rewrites the generation without the deleted record. IDs increase
monotonically, and paginated reads return up to eight records after
an exclusive ID cursor. A page scans at most the configured record
limit and validates the generation before returning results.

The isolated store targets 128 contacts and 256 SMS. Callers provide
page buffers. The store streams one record at a time and reports full
storage without evicting existing records. The ESP adapter takes an
already mounted LittleFS path. Existing applications still use their
legacy NVS records pending the migration task. One full-store host
append programmed 94,848 bytes and erased 24 blocks because the
current implementation replaces the message generation on each write.

To run the synthetic LittleFS test, download and unpack
[LittleFS v2.9.3](https://github.com/littlefs-project/littlefs/tree/v2.9.3)
and set `atlas_lfs_src` to its source directory. From the firmware
repository's Git root, run the following commands. Tests format only
the in-memory 512 KiB fixture.

```bash
atlas_store_test_dir=$(mktemp -d)
atlas_store_flags=(-O2 -Wall -Wextra -fsanitize=undefined,bounds -fno-sanitize-recover=all)
cc -std=c99 "${atlas_store_flags[@]}" -DLFS_NO_DEBUG -DLFS_NO_WARN -DLFS_NO_ERROR \
  -c "$atlas_lfs_src/lfs.c" -o "$atlas_store_test_dir/lfs.o"
cc -std=c99 "${atlas_store_flags[@]}" \
  -c "$atlas_lfs_src/lfs_util.c" -o "$atlas_store_test_dir/lfs_util.o"
g++ -std=c++11 "${atlas_store_flags[@]}" -Werror -I "$atlas_lfs_src" \
  firmware/tests/record_store_test.cpp \
  firmware/src/{records/store,platforms/common/posix/record_files,records/migration,records/tombstones,contacts/contacts,contacts/codec,messages/history,messages/codec,messages/sms_service,messages/sms_pdu,settings/settings,radio/radio}.cpp \
  "$atlas_store_test_dir/lfs.o" "$atlas_store_test_dir/lfs_util.o" \
  -o "$atlas_store_test_dir/record-store-test"
"$atlas_store_test_dir/record-store-test"
```

## Jstn OS 002 legacy migration and candidate record layout

The migration coordinator handles
an explicitly mounted LittleFS destination. It reads three production
NVS keys through the existing V1 readers. A retry accepts an exact
preexisting migrated collection and reports a conflict for different
records. The destination marker follows both verified collections and
contains the migrated preferences. Once the marker exists, reruns check
the collections without overwriting newer data. Historical unread state
is absent from the legacy records.

The `t-deck-pro` image remains the checkpoint-20 rollback build and serves
contacts, SMS and settings from the legacy NVS keys. Build the production
storage candidate with:

```bash
.venv/bin/python -m platformio run -d firmware -e t-deck-pro-littlefs
```

The candidate uses a separate partition table with a 512 KiB `atlasdata`
region at `0xc10000`. On startup it checks the partition identity and layout,
formats only a wholly erased partition, mounts with automatic
format-on-failure disabled, and runs the existing recoverable migration before
enabling SMS. The original NVS keys are preserved. A mount or migration failure
disables Messages and leaves existing media unchanged.

The Arduino setup/loop task maintains the conversation index and stages
up to four visible SMS records in static RAM. It publishes the cache only after the record
store validates the full generation. This keeps the snapshot off the loop stack
during LittleFS reads. The loop stack limit and watchdog settings are unchanged.

Building `t-deck-pro-records-layout` still prepares the partition table without
activating the LittleFS application path.
It shortens the second OTA slot to `0x5c0000` bytes, retaining its start
address. NVS, SPIFFS, OTA metadata, the first application slot and the
core dump keep their offsets and sizes. The layout build is for review.
The checkpoint-20 rollback can read its preserved NVS but cannot see SMS
written only to LittleFS; export and reconcile newer records before a
data-preserving downgrade. Follow the task card's migration and rollback notes.

The synthetic test command above also exercises V1 and V2 SMS
migration, interrupted retries, destination conflicts, incomplete
commits, and preservation of the source NVS bytes.

## Jstn OS 002 archive, diagnostic export and cellular fixtures

The archive fixture uses an internal journal and an explicitly
identified destination. It verifies a committed copy before a
separate reclaim action may remove the exact source batch.
Internal reclaim must include an atomic, durable retirement receipt
so a retry after interruption cannot remove a batch twice. Archive
reads return up to four records after an exclusive ID cursor.
The fixture has one active journal and handles one unresolved batch
at a time. Production mount identity, the durable internal retirement
adapter, and power-cut behavior on a real FAT card still need validation.

The diagnostic exporter accepts numeric summary fields only. It stages
and publishes into one of four explicit slots, with a 512-byte limit
per file. The serial diagnostic path remains available. The archive
and export fixtures currently have no production shell action.
The SD write fixture's `V` command checks the full contents of each
export slot after remount, including the final newline and end of file.

Build `t-deck-pro-cellular-probe` for the isolated wake and voice
fixture. It starts with the modem rail off. Explicit bench commands
can start the existing modem session, observe incoming signalling,
answer an observed incoming call, and query voice controls. There are
no dial or SMS-send commands. Verify the modem-equipped revision,
measured RI polarity and authorization before carrier tests.

| Serial input | Observation |
| --- | --- |
| `?` | Command list |
| `p`, `W` | RI, DTR and key levels with awake edge counts, or the last sleep observation |
| `m`, `v`, `w` | Start registration, query firmware, and query current operator |
| `n`, `D` | Save current inbound SMS indication or DTR sleep settings, then apply the temporary test mode |
| `l` or `h` | One low or high RI light-sleep trial with a rescue timer |
| `a`, `x`, `s` | Answer an observed incoming call, hang up, and query call state |
| `u`, `G`, `q` | Query mute and gain, or restore saved modem settings and power down |
| `:<redacted AT line>` | Numeric voice event, call index and direction, with no echo of the source text |

The 002-25 host state machine converges ring, dialing, alerting, active,
held and terminal URCs into one CallRecord. It preserves unknown caller/time
as explicit empty or zero fields and emits one completed record for the
observed call. Durations use monotonic elapsed seconds; missed, busy,
no-answer and no-dialtone outcomes remain distinct. Call records use the
bounded record-store format and are not written by the voice observation
bench.

The 002-26 Phone core validates typed numbers, preserves an interrupted
draft generation and exposes a single exclusive overlay. The 002-27 wake
reconciler latches RI/key triggers and blocks resleep while call, input,
storage or inbox work remains unresolved. These are host replay components;
registered standby and live voice/SMS behavior still require the owner gates.

The wake log separates an already-pending edge or level, the ESP sleep
return and wake cause, and post-wake pin/edge observations. A narrow
pulse can still fall between disabling edge interrupts and arming
level wake. Capture oscilloscope evidence across the sleep boundary.
The keypad FIFO reports whether a real key press was observed. See the
[board pin map](https://wiki.lilygo.cc/products/t-deck-series/t-deck-pro/)
and [ESP32-S3 sleep API](https://docs.espressif.com/projects/esp-idf/en/v4.4.8/esp32s3/api-reference/system/sleep_modes.html).

From the firmware repository root, run the combined host fixtures.

```bash
atlas_bench_dir=$(mktemp -d)
g++ -std=c++11 -O2 -Wall -Wextra -Werror -fsanitize=undefined,bounds \
  -fno-sanitize-recover=all firmware/tests/archive_bench_test.cpp \
  firmware/src/archive/archive.cpp firmware/src/diagnostics/export.cpp \
  firmware/src/cellular/bench_observation.cpp firmware/src/cellular/{call_state,call_codec}.cpp \
  firmware/src/cellular/phone_state.cpp firmware/src/cellular/wake_reconciliation.cpp \
  -o "$atlas_bench_dir/archive-bench-test"
"$atlas_bench_dir/archive-bench-test"
```

### Disposable FAT session

`t-deck-pro-sd-write-fixture` uses the shared SPI bus and the pinned SD
driver fix. Its mount command disables formatting. It writes within
the dedicated FAT directory `AT15B001` and records a card identity
there. Start with `i` then `M`. Commands `A` and `Z` copy a synthetic
batch at normal or paced speed. `P` reads a page, `G` explicitly
reclaims in the RAM-only source, and `N` selects another batch.
`E` exports a numeric report, `X` pauses inside a synthetic export
for timed removal, and `V` reads the four report headers back.
Use `q` to release card access before changing cards.

Archive files are immutable; a FAT diagnostic replacement temporarily
keeps the previous report under a backup suffix. The synthetic journal
and retirement state live in RAM for this bench. They do not authorize
the same reclaim sequence for live contacts or SMS.

## Jstn OS 002 modem transaction ownership

The regular modem UART assigns commands to session or SMS ownership.
Command finals release ownership before follow-up commands. Stored-SMS
notifications are delivered independently. An overlong line increments
a numeric diagnostic counter and causes transport recovery. Pending
SMS data already submitted to the modem retains its uncertain outcome
on recovery. Run the focused host replay from the repository root.

```bash
atlas_modem_test_dir=$(mktemp -d)
g++ -std=c++11 -Wall -Wextra -Werror firmware/tests/modem_transaction_test.cpp \
  -o "$atlas_modem_test_dir/modem-transaction-test"
"$atlas_modem_test_dir/modem-transaction-test"
```

### Awake calling in the production LittleFS candidate

Phone opens a temporary cellular session while awake. Enable **Settings →
Cellular → SMS** to keep registration across screens. In Phone, type a number and
press Enter to dial. From a Contact detail, Enter loads its number in Phone.
The [call screen](../docs/presentation.md#call-screens) covers the current
app and keeps its draft. A matching saved contact shows a name
and initials. Other callers show their number when available. A late
number can replace **Unknown caller**. A withheld ID shows **Private number**.
For Indian numbers, a saved ten-digit number also matches a caller with
a `+91`, `91`, `0091` or `0` prefix, and vice versa. A full match takes
priority. For older duplicate entries, [caller lookup](../docs/modem-transport.md#live-caller-identity)
shows the name if the best matches agree. If their names differ, the
number stays visible until you resolve the conflict in Contacts.

| Screen | Touch | Keyboard |
| --- | --- | --- |
| Incoming call | Tap **Accept** or **Decline** once | Enter answers, Backspace declines |
| Dialing | Locked | Backspace cancels |
| In call or On hold | Locked | Backspace hangs up |
| Answering, Declining or Ending call | Locked | Wait for confirmation or a retry message |

The T-Deck has no proximity sensor. Touch stays locked throughout a
connected call. Lift your finger and tap again after the previous app
returns. A failed command permits another attempt. Decline, cancel and
hang-up use `AT+CHUP`. The screen waits for an end notification or two
successful empty call lists before returning to the app.

Voice commands and call-state queries share the modem transaction owner with
SMS and registration. Confirmed observations feed the bounded LittleFS call
store. Incoming identity is used only on the live screen. Incoming history
addresses, trusted timestamps and elapsed duration remain pending.
The candidate inhibits sleep while handling a call. Owner-authorized voice,
audio and panel checks are pending. See [Registered standby trial](#registered-standby-trial).

### Registration intent and reconnect

The existing messaging preference requests modem registration across
apps. Cellular Diagnostics retains its temporary session when messaging
is off. Shutdown, manual disable and sleep with modem shutdown cancel
pending retries. The standby profiles continue scheduled retries while
asleep if Cellular and SMS are both enabled.
After a fatal transport or modem-start failure the retry delay doubles
from two seconds to a maximum of sixty seconds and resets after
registration. Settings and SIM readiness remain observable through
the existing modem snapshot.

From the Git root, run the fake-clock retry check.

```bash
atlas_retry_test_dir=$(mktemp -d)
g++ -std=c++11 -Wall -Wextra -Werror firmware/tests/cellular_reconnect_test.cpp \
  -o "$atlas_retry_test_dir/reconnect-test"
"$atlas_retry_test_dir/reconnect-test"
```

### Bounded power quiesce

A manual sleep or shutdown request waits up to 15 seconds for outstanding
modem and local storage work before submitting the terminal display
frame. A busy timeout returns to the Power screen. Each new
request starts a fresh deadline. Completion of the
matching terminal frame is required before the board changes power state.

### SMS service on a fixture volume

The modem service accepts a record backend. The normal T-Deck build
uses the existing NVS history. The host LittleFS fixture selects the
file-backed adapter and replays modem receive and submit, remounting
between service sessions. A prior uncertain send is history only and
does not enqueue a retry. Stored modem copies remain untouched.

The [legacy blob port](../docs/legacy-blob-port.md) moves existing storage
declarations to neutral headers. Contacts/preferences remain NVS-authoritative;
no data format, key, migration or physical storage operation changes.

The [transactional Files/mount guide](../docs/transactional-files.md) maps the
neutral Files interface, explicit common POSIX provider and ESP mount adapter.
The record test recipe above uses the moved provider CPP. Partition layout and
format-only-erased policy remain unchanged; no format-on-mount-failure fallback.

## Shared cooperative runtime (003-14)

Arduino setup/loop now instantiate the same SDK-free startup/tick used by native
profile replay. Existing hardware/service implementations and state stay in main
through static native hooks. See [runtime ownership and tests](../docs/runtime-extraction.md).
The candidate is not yet physically accepted; no additional flash is implied.
