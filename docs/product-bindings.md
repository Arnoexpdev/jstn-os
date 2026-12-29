# T-Deck Pro product and board binding

[Board definitions](../firmware/src/boards/t-deck-pro/) describe the hardware.
The [PlatformIO profiles](../firmware/products/t-deck-pro/profiles.ini) select
the firmware features, build flags and partition layout.

## Compatibility with existing devices

The Jstn OS rename keeps the PlatformIO environment names, `ATLAS_*`
build flags and native `atlas_*` targets stable. Leave the `atlas001` NVS
namespace and `atlasdata` partition label unchanged so existing firmware
and new builds can find the same data. The rename requires no storage
migration. Always match the [profile layout](../firmware/README.md#build-profiles)
to the board before installation.

USB-enabled builds identify as `Jstn OS Gadget`. The [USB helper](../tools/import_chat_key.py)
also recognizes the previous product name. The USB vendor and product IDs,
key import protocol and diagnostic formats are unchanged.

## Maps profile

The separate [offline Maps feature](offline-maps-design.md) adds a twentieth
profile. It inherits keyboard wake, USB Gadget and the records partition, selects QSPI
PSRAM, enables `ATLAS_MAPS_DEVICE` and uses the existing SD build adjustment.
Only that profile starts the map worker and GPS. The board header adds
GPS enable 39, RX 44 and TX 43 alongside the 23 original constants.

## Source and configuration ownership

| Location | Owns | Compatibility |
| --- | --- | --- |
| [boards/t-deck-pro/board.h](../firmware/src/boards/t-deck-pro/board.h) | Pin and dimension constants in namespace `board`. | Existing values preserved. No feature macros, policy or SDK includes. |
| [platform/board.h](../firmware/src/platform/board.h) | Forwarding include for existing adapters/probes. | Existing includes and `board::` names remain valid. No consumer move required. |
| [board JSON](../firmware/boards/jstn-os-t-deck-pro.json) | ESP32-S3 build/upload facts: 240 MHz CPU, 80 MHz QIO flash, 16 MB flash, SDK variant/default partition selection. | Use `board = jstn-os-t-deck-pro`. Only the manifest name and board ID changed. Flash settings and USB IDs stay the same. |
| [record partition CSV](../firmware/partitions/records.csv) | Existing record-capable partition layout. | Same path and exact bytes. Other profiles retain the SDK default 16 MB table. |
| [product profiles](../firmware/products/t-deck-pro/profiles.ini) | All 20 named environments, feature flags, SDK/library pins, filters, scripts and partition overrides. | Original 19 environment sections preserved. |
| [firmware/platformio.ini](../firmware/platformio.ini) | Stable project entry point, default environment and explicit product config include. | `default_envs = t-deck-pro`; `extra_configs` loads the single T-Deck Pro profile file. |

Bus setup and device operations remain in the current adapters/entrypoints.
For example, shared SPI safe chip-select ordering and `SPI.begin` remain in
`platform/display.cpp`; I2C/UART setup and interrupt/wake policy stay at their
existing consumers. This card moves declarations/configuration only. Keyboard
mapping and touch protocol extraction belong to 003-11/12, bus ownership to
003-13, and runtime composition to 003-14.

## Select a profile

From the repository root, use the existing build command, for example:

```bash
platformio run -d firmware -e t-deck-pro-keyboard-wake
platformio project config -d firmware --json-output
```

Or run `platformio run -e ...` inside `firmware`. The second command shows the
resolved configuration, including inheritance/interpolation from the included
product file. Relative partition/script/source paths remain relative to the
firmware project, not the product file's directory. Build does not flash.

| Environment | Existing role / feature | Entry |
| --- | --- | --- |
| `t-deck-pro` | Default legacy-storage product | `main.cpp` |
| `t-deck-pro-input-probe` | Keyboard/touch probe | `input_probe.cpp` |
| `t-deck-pro-bench-fixtures` | Synthetic built-in fixtures | `main.cpp` |
| `t-deck-pro-power-bench` | Power fixture | `main.cpp` |
| `t-deck-pro-settings-bench` | Settings fixture | `main.cpp` |
| `t-deck-pro-contacts-bench` | Contacts fixture | `main.cpp` |
| `t-deck-pro-sms-bench` | SMS fixture | `main.cpp` |
| `t-deck-pro-psram-disabled-probe` | PSRAM observations, default memory type | `main.cpp` |
| `t-deck-pro-psram-opi-probe` | Existing QIO/OPI selection and PSRAM define | `main.cpp` |
| `t-deck-pro-psram-qspi-probe` | Existing QIO/QSPI selection and PSRAM define | `main.cpp` |
| `t-deck-pro-metrics` | Periodic metrics | `main.cpp` |
| `t-deck-pro-crash-bench` | Crash fixture | `main.cpp` |
| `t-deck-pro-storage-probe` | Existing diagnostic storage probe | `storage_probe.cpp` |
| `t-deck-pro-records-layout` | Record partition selection, legacy behavior | `main.cpp` |
| `t-deck-pro-littlefs` | Existing production record store | `main.cpp` |
| `t-deck-pro-keyboard-wake` | LittleFS + standby + keyboard-only wake + [TinyUSB CDC and HID](version-4-ad-hoc-mobile-improvements/gadget.md) | `main.cpp` |
| `t-deck-pro-standby-trial` | LittleFS + standby trial | `main.cpp` |
| `t-deck-pro-cellular-probe` | Explicit isolated cellular live-fixture sources | `cellular_probe.cpp` |
| `t-deck-pro-sd-write-fixture` | Separately authorized SD write fixture | `storage_probe.cpp` |
| `t-deck-pro-maps` | USB Gadget, Bengaluru Maps, GPS, read-only SD access, Wi-Fi and Chat | `main.cpp` |

The product configuration preserves original filters so only one application
`setup/loop` entry is linked. Probe/fixture actions retain their separate physical
authorization gates. None are run by configuring, building or native testing.

## Portable consumers and future products

Physical pins and board compile macros stay at binding/adapter scope. The
[portable target graph](native-boundaries.md) does not own/import this board
header. Its existing source/include scan, actual CMake graph and compiler
transitive dependency checks continue unchanged; no new board exception or
global include directory is added. A separate board-only native check freezes
the accepted 23 values through the compatibility header. Another translation
unit compiles the canonical header independently under plain C++11, without SDK.

Existing OS-facing inputs remain `shell::State` availability flags (keyboard,
touch, voice), service/status snapshots and the current logical 240x320 layout.
The T-Deck Pro binding supplies physical dimensions; this card does not feed
pins or `ATLAS_*` profile macros into pure core targets. Runtime injection of
capabilities is 003-14/17; configurable logical viewport, actual drawable size,
capability diagnostics and inverse pointer transform are 003-18/20/21.
No new generic capability API or second product implementation is introduced.

The [desktop preview](desktop-preview.md) and [Pi image tools](../products/pi3b-plus/README.md)
share Linux providers. The Pi boot files, device tree and seat configuration
belong to the product image. Keep board-specific macros out of shared code.

## Verification

Build the selected profiles using the [firmware guide](../firmware/README.md).
Run the [native checks](native-tests.md) and verify the board pins and profile
flags whenever changing the hardware binding. Preserve a matching firmware
backup and check the partition table before any device installation.
