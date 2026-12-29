# Native component boundaries

The component targets compile canonical production sources in place. The
[blob extraction](legacy-blob-port.md) removes platform storage include
allowances; [003-08 Files separation](transactional-files.md) now isolates the
virtual contract from the provider. [003-09 record services](record-services.md) separate codecs and persistence.
The [manifest](../cmake/components.json) records the current contract revision.
This is an incremental graph, not the complete independent OS.

## Build and verification

Use [native setup](native-tests.md): CMake 3.20+, Python 3.9+, GCC or Clang,
standard C++11. The normal build compiles 28 component groups and checks
standalone headers, nine pure-component link probes and compiler dependencies.
Default CTest includes the 18 baseline suites, boundary checks, provider and
runtime tests, [framebuffer references](presentation.md) and the
[modem replays](modem-transport.md). The optional
[SDL2 desktop](desktop-preview.md) adds two X11 checks.
The rule-tool entry runs ten positive/negative enforcement tests.

For components, runnable shell fixture and board checks without downloading
LittleFS or building the baseline test collection:

```bash
cmake -S . -B build/components -DBUILD_TESTING=OFF
cmake --build build/components --parallel 4
```

`atlas_component_checks` always builds and is a dependency of `atlas_native_tests`.
It checks the explicit [manifest](../cmake/components.json), actual configured
[CMake targets](../cmake/PortableTargets.cmake) and compiler commands. Reports
under `<build>/boundaries/` include `source.json`, `targets.tsv`, `compiled.json`
and, after CTest, `ctest.json`. Every monitored header gets a separate C++11
translation unit with only the production include root. Pure-library probes
reference every implementation object through existing exported symbols.

## Current graph

The manifest owns every selected source/header once. Missing/stale direct edges
and cycles fail. Pure and contract groups admit only pure/contract dependencies.
Portable services can also depend on other services. Providers are bound
at final link. [Product checks](../cmake/ProductBoundaries.cmake) verify root
sources, definitions and direct links for both presenters and Linux executables.
Contract revision `v4-standby-r1` covers 28 groups and 36 pins.
The [standby fix](native-tests.md#sleep-and-keypad-regression-checks) updates the
quiesce, suspend, power coordinator and runtime pins.
The [Wi-Fi update](version-4-ad-hoc-mobile-improvements/wifi.md) adds
field and view headers to the shell and draft and scan helpers to the
runtime. The runtime, render queue and Settings painter pins changed.
The [Chat change](version-4-ad-hoc-mobile-improvements/chat.md) updates
the shared painter, status, Settings, shade, runtime and modem contracts.
Portable state and the service port live in [online](../firmware/src/online).
The ESP [binding](../firmware/src/platform/internet.cpp) owns Wi-Fi, credentials,
the TLS worker and NVS. Only the Maps device installs it. Host replay keeps
the service unset and the `internet` fixture injects synthetic files and a port.

The previous revision changed shared painter and runtime pins for [Extras](version-4-ad-hoc-mobile-improvements/home.md#extras).
The shell owns the die model and painter. Native bindings supply random words.
The Home heading continues to use the shell's page name.
The [shade revision](version-4-ad-hoc-mobile-improvements/notification-shade.md)
adds `shell/shade_view.h` and updates the runtime, shared, status and
Settings painters. The
[mobile revision](version-4-ad-hoc-mobile-improvements/README.md) adds the
Settings painter, updates the runtime and both the shared and status
painters, and retains the existing component graph. The
[power face revision](presentation.md#sleep-and-shutdown-faces) pins
the new face painter, updates the main painter and power coordinator,
and keeps the generated artwork in the shell component. The call
revision adds the call painter and updates the input, runtime, painting
and render queue contracts for [call controls](presentation.md#call-screens).
The dependency test verifies
the [117-file map](../versions/003/FILE-MAP.md) and checks for unowned files.

| Target | Kind | Direct dependencies |
| --- | --- | --- |
| `atlas_domain` | pure | None |
| `atlas_modem_protocol` | pure | None |
| `atlas_telephony` | pure | `atlas_modem_protocol`, `atlas_record_codecs` |
| `atlas_input` | pure | None |
| `atlas_diagnostics` | pure | None |
| `atlas_hal` | contract | None |
| `atlas_blob` | contract | None |
| `atlas_legacy_data` | service | `atlas_blob`, `atlas_domain`, `atlas_record_codecs` |
| `atlas_messages` | service | `atlas_legacy_data`, `atlas_record_types`, `atlas_sms_protocol` |
| `atlas_a7682e` | service | `atlas_modem_protocol`, `atlas_telephony`, `atlas_messages` |
| `atlas_migration` | service | `atlas_hal`, `atlas_legacy_data`, `atlas_record_store`, `atlas_record_wire` |
| `atlas_archive` | pure | `atlas_hal`, `atlas_record_wire` |
| `atlas_shell` | service | `atlas_blob`, `atlas_domain`, `atlas_legacy_data`, `atlas_modem_protocol`, `atlas_sms_protocol`, `atlas_telephony` |
| `atlas_posix_files` | provider | `atlas_hal` |
| `atlas_record_types` | contract | None |
| `atlas_record_codecs` | pure | `atlas_record_types` |
| `atlas_record_store` | pure | `atlas_hal`, `atlas_record_codecs`, `atlas_record_types`, `atlas_record_wire` |
| `atlas_record_wire` | contract | `atlas_hal` |
| `atlas_sms_protocol` | pure | `atlas_record_types` |
| `atlas_linux_files` | provider | `atlas_hal` |
| `atlas_linux_blob` | provider | `atlas_linux_files`, `atlas_blob` |
| `atlas_keyboard_input` | contract | None |
| `atlas_tca8418` | contract | `atlas_keyboard_input` |
| `atlas_touch_input` | contract | None |
| `atlas_cst66xx` | contract | `atlas_touch_input` |
| `atlas_spi_lease` | contract | None |
| `atlas_storage_probe` | contract | `atlas_spi_lease` |
| `atlas_runtime` | service | `atlas_telephony`, `atlas_shell`, `atlas_input`, `atlas_domain`, `atlas_diagnostics`, `atlas_modem_protocol`, `atlas_hal`, `atlas_messages`, `atlas_record_types` |

The groups own 34 implementations and 103 headers. `atlas_hal` exposes neutral
`os/hal/files.h` and the old records forwarding header. `atlas_record_codecs`
owns existing codecs; `atlas_record_store` owns Store/Inbox/tombstones and the
SmsRecords adapter without legacy/controller linkage. `atlas_migration` explicitly
binds legacy readers to records. `atlas_archive` is pure but still fixture-only.
Legacy data and dual-mode SMS services retain explicit abstract blob requirements;
no storage backend is selected by a service. See [ownership](record-services.md).
The ESP VFS provider is preserved. 003-10 adds the separate private Linux provider;
003-29 retains these provider paths.

`atlas_blob` owns `os/hal/blob_store.h` and `os/hal/storage_capacity.h`. No selected
component owns or imports `platform/nvs_store.h`: all four former include
allowances are removed, and the rule tool rejects platform files/old allowances.
The real `platform/nvs_store.cpp` remains in PlatformIO and the existing isolated
SDK adapter unit test. Only `atlas_test_storage` sees `firmware/tests/fakes`. The separate SDK mount/boot
fixture alone sees `tools/native/mount_fakes`; no core target imports either.
That permanent adapter test is distinct from a core exception. Both test-only board-path transitions are removed: keyboard wake helper in
003-11 and storage-probe helpers in 003-13. No include allowance remains.

The separately declared [native backend](../cmake/LegacyBlob.cmake)
`atlas_blob_fixture` implements the existing global blob functions in memory.
It is linked explicitly to `atlas_shell_harness` and `atlas_blob_port_check`,
not to the contract or domain libraries. No native fixture is selected by
PlatformIO. No fake SDK include or global mock binding is added.

## Contract revision 003-09-r1

Seven prior pins retain their bytes. Nine pins cover extracted DTOs, codec
interfaces and SmsRecords; signatures, wire semantics, enum values and capacities
are preserved. Coordinated changes require consumer tests, documentation and
owner review. Hashes detect drift; they do not enforce authorization.

| Contract | SHA-256 |
| --- | --- |
| `shell/input_dispatch.h` | `0da5724f6a2ffc0ba0a88dcfd9f34d192c92a01804cf2e554b815219a827eecb` |
| `power/quiesce.h` | `bbef9139d3494e4cdaabf3d42d95a09c60255973b77a2921da3df30c137a2a0e` |
| `os/hal/files.h` | `c5b3eb592978b72895bf5acf71d4fc5505b0d4831041b4037a132f1f733d6a10` |
| `os/hal/blob_store.h` | `7c51ccf8be23da76c2a5247f728c095f7ec43e0d0d7b16347c37faa731252e08` |
| `os/hal/storage_capacity.h` | `f9529b50dd62ba311de1f76db33dbe1a4d8672c8f4c5036fcc324246831c7c16` |
| `cellular/cellular.h` | `8229119b69e7bc81f9f4073072871e68586fc838ab196e2b5469111182e00cae` |
| `radio/radio.h` | `08e27bf11512ed87f0d09785dc533a469843c4db06699342283da2606065eef6` |
| `contacts/types.h` | `38dec14de26358197b0691ac50dd0528fbb0a3cdd311ddb8799727d612ac7913` |
| `messages/types.h` | `dcfaf2771e9a636d3a4ff75e87bd34e0b174945c160f5ef13a2917361c97b72c` |
| `cellular/call_types.h` | `312862a75fe482457a79b4640da834071c3b82743d68b02bceee5e26c33008d5` |
| `records/types.h` | `e11247b5da90251167c708a4f158e548d85cf41ddb867e748d8fa57dc93f1b83` |
| `contacts/codec.h` | `5803f09da0473a5942a6853967bff873c885f8c36969dac2309b3e9ccf72b263` |
| `messages/codec.h` | `7ead4a272b4942aaa8007e2260caee4e8352a809ea1da3d0568b504bba365631` |
| `cellular/call_codec.h` | `024be34fe25f6793cb7d73db0bfe7a4a26ebeb75e54e53533156fe07d227be52` |
| `records/codecs.h` | `5ef62ab38430678b5d903a417c2ccbbb80cd5194999fda62e1fad6993f62f08c` |
| `messages/sms_records.h` | `7caab0f012edd8510de76c6fba6ba3e86490efadb3b54f91070c8bcead637283` |

## Enforcement and limits

The rule tool scans literal includes (including inactive branches), verifies
ownership and standard-header allowances, rejects SDK/platform includes and
platform selection in monitored core, and validates actual CMake source/link/
include properties. It reruns the compiler with actual flags and `-MM`, then
checks transitive non-system headers against the declared component closure.
System/toolchain headers remain the compiler's responsibility. This is a
monitored subset, not a general C++ parser or sandbox for untrusted compiler
flags. Board-only checks remain separate from pure components.

Baseline suites retain their original per-suite sanitizer modes and production
sources. Component libraries/probes and the new seam checks build separately
with C++11/strict warnings; they do not replace the sanitized baseline tests.
Runtime, rendering, complete Linux products, physical behavior and prior
resource/watchdog/USB checks remain outside the scope of this graph.

003-10 adds `atlas_linux_files` (provider → atlas_hal) and `atlas_linux_blob`
(provider → atlas_linux_files + atlas_blob), excluded from all ESP source selections.
003-29 retained both paths. The existing 16 neutral contract pins
remain at 003-09-r1. See [private storage](private-storage.md).

003-11 adds header-only `atlas_keyboard_input` (unchanged Event/HeldKeys/WakeSequence)
and `atlas_tca8418` (static Port/Layout protocol, depends only on that input header).
Two new pins give 18 at 003-11-r1; the prior 16 remain byte-identical. The power test
now includes the neutral input header and drops its platform allowance. Board
layout/ESP vendor binding stay separate. See [keyboard ownership](keyboard.md).

003-12 adds header-only `atlas_touch_input` (unchanged Point) and `atlas_cst66xx`
(pure report decoder/static protocol, depending only on that Point contract).
Three new pins give 21 at 003-12-r1; prior 18 remain exact. Board bounds and the
ESP reset/IRQ/volatile pending lifecycle stay in separate bindings. See [touch](touch.md).

003-13 adds `atlas_spi_lease` and `atlas_storage_probe` (depends only on the lease),
with the existing pure helper bodies and compatible alias. Two new pins give 23
at 003-13-r1; prior 21 unchanged. The last test-only platform include allowance is
removed. Board/native bus bindings stay separate from pure headers. [Ownership](buses.md).

003-14 adds the SDK-free shared [startup/tick](runtime-extraction.md), with a
new pinned os/runtime.h contract (24 pins; previous23 unchanged). Native hooks
remain outside the component; profile policy and shell coupling are explicit
transitions. Actual host replay instantiates15 profiles; no SDK exception added.

See [headless runtime](headless-runtime.md) for shared app controllers, diagnostics and private restart checks.

003-18/19 add viewport and operation trace tests. The graph checks 27 pins, including paint, viewport and snapshot lifetime. [Presentation](presentation.md).

003-24 updates the [runtime](../firmware/src/os/runtime.h) pin to
`bbf55b6c50fffc1944d365500039f1c5c102f43e3eb99659b393c3f80badd645`.
The shared [telephony service](modem-transport.md) consumes normalized
observations and call state. The A7682E controller remains a separate target.

The [Messages revision](messages.md) updates the painter, render queue and
runtime pins. The shell reuses `atlas_sms_protocol` for recipient validation
and GSM text length. The controller owns history scans and read/delete
actions. Rendering has no storage or transport dependency.

The [status bar](presentation.md#status-bar) revision updates the painter
pin and adds the shell's `status_view.h` pin. It reuses the existing canvas,
snapshot and service boundaries.
