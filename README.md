# Jstn OS

Jstn OS (*just an OS*) is an open-source project to build **one lightweight
operating environment for IoT devices, phones and desktops**.

The idea is to **write a Jstn app once** and use it wherever Jstn OS runs.
On a desktop, Jstn OS would run on top of Linux so you could use those
same apps alongside your existing Linux applications.

[Roadmap](#roadmap) · [Get the source](#get-the-source) · [Build for the T-Deck Pro](#build-for-the-t-deck-pro) · [Try the Linux preview](docs/desktop-preview.md)

## What works today

We started with a minimalist phone on the **LilyGO T-Deck Pro**. The
experimental firmware runs on the ESP32-S3 and uses a physical keyboard,
touchscreen and 240 × 320 e-paper display. The Linux preview runs the
same interface in a window with keyboard and mouse input.

Try **Extras → Dice**. Tap the die on the phone or click it in the Linux
window. Both use the same code to [roll the die](firmware/src/apps/dice.h)
and [draw the result](firmware/src/apps/dice_view.h).

| Home | Quick settings | Wi-Fi |
| --- | --- | --- |
| ![Home screen with six visible apps](docs/version-4-ad-hoc-mobile-improvements/home-first.png) | ![Notification shade with radio controls](docs/version-4-ad-hoc-mobile-improvements/chat-shade.png) | ![Wi-Fi networks and signal levels](docs/version-4-ad-hoc-mobile-improvements/wifi.png) |

These previews use synthetic data. Features vary by build profile.

## Roadmap

| Area | Today | Where we're headed |
| --- | --- | --- |
| Mobile and IoT devices | [T-Deck Pro firmware](firmware/README.md) | Bring Jstn OS to other handhelds like the T-Deck Pro and to small IoT devices with different displays and controls. |
| Jstn apps | A [shared runtime](docs/runtime-extraction.md) for built-in apps | Give developers a common way to draw screens, handle input and save data so they can build an app for multiple devices. |
| Linux desktop | A [windowed preview](docs/desktop-preview.md) and [experimental Raspberry Pi tooling](products/pi3b-plus/README.md) | Build a desktop environment where you can launch and switch between Jstn apps and native Linux applications. |

Imagine a single Jstn timer app. On an IoT device, it could run in
firmware and start with a physical button. On a phone, you'd tap the
screen. On a desktop, you could keep the timer open beside your Linux
browser.

## Get the source

**Jstn OS is distributed as source only.** You build the firmware locally.
The download excludes compiled firmware, Raspberry Pi images and offline
map data.

On GitHub, select **Code → Download ZIP** and extract the archive. Open a
terminal in the folder containing `firmware/platformio.ini`. If you prefer
Git, use these commands instead.

```sh
git clone https://github.com/Arnoexpdev/jstn-os.git
cd jstn-os
```

From that folder you can [build the firmware](#build-for-the-t-deck-pro)
or [run the host tests](#try-it-without-a-board). The two builds are
independent. Neither requires a connected board, SIM, API key or map package.

## Build for the T-Deck Pro

On macOS or Linux, start with Python 3 (tested with 3.12), `venv`, `pip`,
internet access and several gigabytes of free disk space. PlatformIO
downloads the ESP32-S3 toolchain, Arduino SDK and board libraries on the
first build. The example selects the Maps profile with GPS, keyboard wake,
Wi-Fi and Chat.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install 'platformio==6.1.19'
export PLATFORMIO_CORE_DIR="$PWD/.pio/core"
export PLATFORMIO_SETTING_ENABLE_TELEMETRY=no
.venv/bin/python -m platformio run -d firmware -e t-deck-pro-maps
```

Look for **SUCCESS** and the app image at
`firmware/.pio/build/t-deck-pro-maps/firmware.bin`. The build leaves the
board untouched. This file contains only the app. Check the
[hardware precautions](#before-using-hardware) before installing anything.

To rebuild, run the last command again. In a new terminal, first return
to the project root and repeat both `export` lines. For the basic profile,
replace `t-deck-pro-maps` with `t-deck-pro` in the command and output path.
The [firmware guide](firmware/README.md#build-profiles) explains the
different storage layouts.

## Try it without a board

This optional path runs tests on your computer using simulated hardware.
Use CMake 3.20 or later, a C/C++ compiler with C99 and C++11 support,
Python 3.9 or later, and Make or Ninja on macOS or Linux. The first
configure downloads a pinned LittleFS release. See the
[native test guide](docs/native-tests.md#dependencies-and-offline-use)
for offline builds.

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Debug
cmake --build build/native --parallel 4
ctest --test-dir build/native --output-on-failure --parallel 4
```

Look for **100% tests passed**. Use the [headless runtime](docs/headless-runtime.md)
to script a session with synthetic messages or try the
[Linux desktop preview](docs/desktop-preview.md) with keyboard and mouse.

## Feature guides

| Feature | Where to start |
| --- | --- |
| Contacts, voice, SMS and local notes | [Calling](firmware/README.md#awake-calling-in-the-production-littlefs-candidate), [Messages](docs/messages.md), [Notes](docs/notes.md) |
| Navigation, settings and battery | [Home](docs/version-4-ad-hoc-mobile-improvements/home.md), [Settings](docs/version-4-ad-hoc-mobile-improvements/README.md), [Sleep](firmware/README.md#sleep-with-sms-enabled) |
| USB keyboard and trackpad | [Gadget](docs/version-4-ad-hoc-mobile-improvements/gadget.md) on USB-enabled builds |
| Offline navigation | [Bengaluru Maps](docs/offline-maps.md) with a separately prepared map package |
| Optional online features | [Wi-Fi](docs/version-4-ad-hoc-mobile-improvements/wifi.md) and [Chat](docs/version-4-ad-hoc-mobile-improvements/chat.md) on the Maps profile |

## Before using hardware

- Confirm the board variant, flash capacity, partition table and active app
  slot. Keep a private backup of the matching firmware and user data.
  Some diagnostic profiles deliberately exercise faults or write to storage.
- Test sleep on battery. USB power changes sleep behavior. Check standby
  without service, unexpected wake-ups, Enter then Space and typing after
  wake on the Maps profile. Intermittent resets and the historical keyboard
  watchdog failure remain under investigation.
- Use test records. Wi-Fi passwords, provider keys and chats are stored
  **unencrypted** on the device. Chat sends requests to the chosen provider.
  Calls, SMS, mobile data and API requests can incur charges.
- Keep device dumps, credentials, private messages, real locations and
  serial logs out of Git and issue reports. Review the [privacy guide](docs/privacy.md).

## Explore the implementation

- [Runtime](docs/runtime-extraction.md), [component boundaries](docs/native-boundaries.md) and [rendering](docs/presentation.md)
- [Keyboard and recovery](docs/keyboard.md), [touch](docs/touch.md), [buses](docs/buses.md) and [modem](docs/modem-transport.md)
- [Record services](docs/record-services.md), [file transactions](docs/transactional-files.md) and [host storage](docs/private-storage.md)
- [ARM64 toolchain](docs/arm64-build.md) and [experimental Raspberry Pi image tooling](products/pi3b-plus/README.md)

## License

Jstn OS is free software under the [GNU General Public License, version 3 only](LICENSE)
(`GPL-3.0-only`). This covers original project code, documentation and artwork
unless a file or the [third-party notices](THIRD_PARTY_NOTICES.md) specifies
other terms. The software comes without warranty to the extent permitted by law.

You may use, modify and sell copies. When distributing covered changes, keep
the license and notices, identify your changes and their dates, and provide
corresponding source for binaries as required by GPLv3. Private modifications
do not need to be published.

**Distribution status** — This repository ships source. Review the
[firmware and device image requirements](THIRD_PARTY_NOTICES.md#distributing-builds)
before shipping binaries or preloaded hardware. The precompiled ESP32 radio
libraries still need a source availability review.

## Credits

The host renderer includes a font from Adafruit GFX. See the
[Adafruit license](tools/native/raster/Adafruit-LICENSE.txt).
The [map builder](tools/maps/build.py) processes separately supplied
OpenStreetMap data. See [attribution and data terms](docs/offline-maps.md#phone-build-and-transfer).
Library versions are pinned in the [firmware profiles](firmware/products/t-deck-pro/profiles.ini)
and [LittleFS configuration](cmake/LittleFS.cmake).
