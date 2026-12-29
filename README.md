# Atlas OS

Atlas OS is an experimental phone interface for the **LilyGO T-Deck Pro**.
It runs on the ESP32-S3 and uses the board’s physical keyboard, touchscreen
and 240 × 320 e-paper display. The shell, storage logic and app controllers
also run on a host computer for testing.

| Home | Quick settings | Wi-Fi |
| --- | --- | --- |
| ![Home screen with six visible apps](docs/version-4-ad-hoc-mobile-improvements/home-first.png) | ![Notification shade with radio controls](docs/version-4-ad-hoc-mobile-improvements/notification-shade.png) | ![Wi-Fi networks and signal levels](docs/version-4-ad-hoc-mobile-improvements/wifi.png) |

These previews use synthetic data. Features vary by build profile.

## Try it without a board

On macOS or Linux, use CMake 3.20 or later, a C/C++ compiler with C99 and
C++11 support, Python 3.9 or later, and Make or Ninja. The first configure
downloads a pinned LittleFS release. The [native test guide](docs/native-tests.md#dependencies-and-offline-use)
also describes offline builds.

```sh
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Debug
cmake --build build/native --parallel 4
ctest --test-dir build/native --output-on-failure --parallel 4
```

Use the [headless runtime](docs/headless-runtime.md) for a scripted session
or the [Linux desktop preview](docs/desktop-preview.md) for a window with
keyboard and mouse input. Host tests use simulated hardware.

## Build for the T-Deck Pro

Run from the repository root. The first build installs toolchains and board
libraries. Allow several gigabytes of local space.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install 'platformio==6.1.19'
export PLATFORMIO_CORE_DIR="$PWD/.pio/core"
export PLATFORMIO_SETTING_ENABLE_TELEMETRY=no
.venv/bin/python -m platformio run -d firmware -e t-deck-pro-maps
```

The command builds `firmware/.pio/build/t-deck-pro-maps/firmware.bin`.
It does not write to a device. Select `t-deck-pro` for the basic
configuration. Check the [profile list](docs/product-bindings.md) and
[firmware guide](firmware/README.md) for storage and hardware differences.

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

Atlas OS is free software under the [GNU General Public License, version 3 only](LICENSE)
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
