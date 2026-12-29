# Native baseline tests

The root [CMake project](../CMakeLists.txt) builds the 18 original host suites and suspend tests
directly from `firmware/src` and `firmware/tests`. The build also checks component boundaries,
standalone headers and link probes.
[Shared startup/tick](runtime-extraction.md) now executes through private host
bindings for 16 main profiles including the experimental [Maps build](offline-maps-design.md).
`gadget_runtime` and `maps_gadget_runtime` exercise [Home scrolling,
Extras, Dice and Gadget](version-4-ad-hoc-mobile-improvements/home.md) on both USB profiles.
The `offline_maps` test builds a synthetic package without downloading OSM
data or installing pyosmium. It checks the visible OpenStreetMap credit and
ODbL label on the menu, browse and navigation screens. The shell harness remains a separate
fixture; the headless executable runs the same runtime. PlatformIO remains
the embedded build entry point.

## Sleep and keypad regression checks

Run the focused subset with
`ctest --test-dir build/native -R 'power|suspend|keyboard|modem|offline_maps' --output-on-failure`.
The coverage fixtures drive the real modem controller through missing SIM,
search, denial, registration, signal loss and retry. The `modem_standby_day` test
alternates simulated coverage every minute for 24 hours with empty inboxes
and checks for progress and unexpected wake events. The keyboard fixture
checks startup, configuration loss, overflow and wrap. Board fakes hold the
interrupt low and exercise timer fallback and rearming. Runtime replay
distinguishes a held touch from the next press during the sleep frame.
The Maps fixture resolves its own temporary root before creating private
storage, including on macOS where /var is a symlink.

## Chat and internet

The [Chat guide](version-4-ad-hoc-mobile-improvements/chat.md) covers the
Maps device. In both Debug and Release the `internet` suite exercises
the real shell, page renderer and service with fake storage and transport.
It checks routing, cancellation on calls, rate errors, rolling history,
eviction, restart, failed publishes, delete confirmation, monthly usage,
network controls, HTTP framing and certificate date boundaries.
The same fixture exercises Google Gemini and OpenAI selection, independent
key slots and usage, failed saves, restarting, chat isolation, manual retry
after an API error and blocking switches during a request. It uses the
board's [account binding](../firmware/src/platform/chat_account.h) against
the in-memory blob fixture. Provider, usage, USB and reply previews use
synthetic content. The helper tests include mismatched USB handshakes.
[Wi-Fi cases](version-4-ad-hoc-mobile-improvements/wifi.md) cover scan
merging, security changes, page gestures, saved and open actions,
confirmation, cursor edits, masking, the reveal timeout and call and
terminal frame privacy. The optional frame directory includes Wi-Fi
list, password, symbols, retry, network details and removal previews. The
`modem_controller` fixture replays socket command completion, binary send,
split hex receive, an interleaved ring, rejection and withdrawal.

Run from the project root after the native build. The optional directory
argument writes PBM frames using synthetic content. USB helper tests use
the PlatformIO Python environment with pyserial and mocked USB devices.
They cover phone selection, missing and busy ports, provider readiness
before the hidden prompt, expiry during entry and single-write delivery.

```bash
mkdir -p build/chat
build/native/atlas_internet build/chat
.venv/bin/python -B tools/native/check_chat_import.py -v
```

The device decoder uses the SDK's cJSON. This extra host check uses the
ESP32-S3 SDK header and matching upstream source only in the ignored build
tree. It is separate from offline CTest. The curl step downloads cJSON
v1.7.15 once. Run after building the firmware with the project-local
PlatformIO core. The test makes no API requests. It checks both hosts,
headers and bounded requests, including maximum escaped history. Gemini
cases cover multi-part text, hidden thoughts, blocked content, token
limits, quota errors and reported usage.

```bash
mkdir -p build/chat/cjson &&
curl --fail --silent --show-error --location --max-time 15 \
  https://raw.githubusercontent.com/DaveGamble/cJSON/v1.7.15/cJSON.c -o build/chat/cjson/cJSON.c &&
echo '971822d8c3cbb22c180f16cea9ef66ee5d3e10dcade6c61d4ac9a18f475d8520  build/chat/cjson/cJSON.c' | shasum -a 256 -c - &&
headDir=.pio/core/packages/framework-arduinoespressif32/tools/sdk/esp32s3/include/json/cJSON &&
clang -I"$headDir" -std=c99 -fsanitize=address,undefined -c build/chat/cjson/cJSON.c -o build/chat/cjson/cJSON.o &&
clang++ -I"$headDir" -std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined -Ifirmware/src tools/native/chat_response_test.cpp build/chat/cjson/cJSON.o -o build/chat/response && build/chat/response && echo 'PASS response fixture'
```

Run the [Chat worker fixture](../tools/native/chat_transport_test.cpp)
with the same cJSON object. Only this command uses the fake Wi-Fi and
TLS headers. It drives both providers and routes through 14 scenarios
each, including a lost SIM socket during setup, cancellation, timeout,
certificate failures, a lost reply and normal delivery. It checks the
exact application bytes and number of connection attempts. It does
not exercise a real TLS stack, radio or provider.

```bash
headDir=.pio/core/packages/framework-arduinoespressif32/tools/sdk/esp32s3/include/json/cJSON
clang++ -I"$headDir" -std=c++11 -Wall -Wextra -Werror -fsanitize=address,undefined -Itools/native/chat_fakes -Ifirmware/src tools/native/chat_transport_test.cpp build/chat/cjson/cJSON.o -o build/chat/transport &&
build/chat/transport && echo 'PASS transport fixture'
```

## Configure, build and run

Use CMake/CTest 3.20 or newer and GCC or Clang with C++11 and C99 support on
Linux or macOS, plus Python 3.9 or newer. Use Make or Ninja for the build.

From the repository root:

```bash
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Debug
cmake --build build/native --parallel 4
ctest --test-dir build/native --output-on-failure --parallel 4
```

The first configure downloads the 252 KiB LittleFS v2.9.3 archive from the
public upstream into the build directory. Its SHA-256 is pinned; the four C/header
files and license are also checked individually before compilation. No Arduino
SDK is needed. All generated files stay in the separate, ignored `build/` tree.

List the suites or build/run one independently:

```bash
ctest --test-dir build/native --show-only
cmake --build build/native --target atlas_test_input_dispatch
ctest --test-dir build/native -R '^input_dispatch$' --output-on-failure
```

`atlas_native_tests` builds the original 18 suites, suspend checks and
native integration tests. Run `ctest --test-dir build/native -N` for the
configured list. M7 ran 90 checks on macOS and 92 including the SDL tests
on Linux. These include 15 runtime replays, pending SMS and storage error
races, and terminal-frame tests with a fake power adapter. Each baseline executable uses its
corresponding `firmware/tests/<name>_test.cpp`. The original assertions remain;
003-07 adds storage fault cases and updates three fixture includes to the neutral
contract. Sanitizer modes stay fixed. In 003-08, the record-suite provider source moves
to its canonical POSIX path; other baseline source lists stay fixed. The record
suite also gains explicit append-interruption coverage. In 003-09 six codec
compilation entries are added to the baseline recipes (67 to 73 C++ entries plus the same two LittleFS C
entries; 69 to 75 total); existing per-suite sanitizer/assertion modes are retained. The
new codec and service fixtures link without legacy storage or modem controllers.

## Dependencies and offline use

[LittleFS.cmake](../cmake/LittleFS.cmake) pins the v2.9.3 archive to
`9cf2e7db673ea27d967a54cdafe8f55a7ffe27c63a2070ff7424fadd559cad67`.
The dependency is test-only, with its two implementation files compiled as C99
into `atlas_test_littlefs`. It does not change the ESP storage dependency.

For a fresh offline configure, point at an already extracted v2.9.3 directory:

```bash
cmake -S . -B build/native-offline \
  -DATLAS_LITTLEFS_SOURCE_DIR="/absolute/path/to/littlefs-2.9.3"
cmake --build build/native-offline --parallel 4
ctest --test-dir build/native-offline --output-on-failure
```

That directory must contain `lfs.c`, `lfs.h`, `lfs_util.c`, `lfs_util.h`, and
`LICENSE.md`, with the pinned bytes. A missing or changed file fails configure.

With the default download already populated in the same build directory,
`-DFETCHCONTENT_FULLY_DISCONNECTED=ON` permits subsequent offline configures.
For an empty cache, use `ATLAS_LITTLEFS_SOURCE_DIR` instead. Upstream CMake build
rules are not executed. Jstn OS selects the C files explicitly.

## Suite and sanitizer parity

[HostTests.cmake](../cmake/HostTests.cmake) declares every test and source list
explicitly. A configure-time inventory check fails if any `*_test.cpp` is missing
from that list. The table maps CTest names to the original recipes in the
[firmware guide](../firmware/README.md).

| CTest name | Executable target | Default sanitizer mode |
| --- | --- | --- |
| `shell` | `atlas_test_shell` | None |
| `storage` | `atlas_test_storage` | None; private fake NVS include |
| `power` | `atlas_test_power` | None |
| `settings_contacts` | `atlas_test_settings_contacts` | None |
| `cellular` | `atlas_test_cellular` | None |
| `sms` | `atlas_test_sms` | undefined, bounds |
| `input_dispatch` | `atlas_test_input_dispatch` | undefined, bounds |
| `log` | `atlas_test_log` | undefined, bounds |
| `crash_report` | `atlas_test_crash_report` | undefined, bounds |
| `runtime_metrics` | `atlas_test_runtime_metrics` | None |
| `render_queue` | `atlas_test_render_queue` | undefined, bounds |
| `storage_probe` | `atlas_test_storage_probe` | None |
| `archive_bench` | `atlas_test_archive_bench` | undefined, bounds; optimized, no recovery |
| `modem_transaction` | `atlas_test_modem_transaction` | None |
| `cellular_reconnect` | `atlas_test_cellular_reconnect` | None |
| `modem_clock` | `atlas_test_modem_clock` | address, undefined; Linux linker `-no-pie` |
| `suspend` | `atlas_test_suspend` | None |
| `power_quiesce` | `atlas_test_power_quiesce` | None |
| `record_store` | `atlas_test_record_store` | undefined, bounds; optimized, no recovery |

All C++ units use C++11, `-Wall -Wextra -Werror`. Assertions are explicitly kept
enabled with `-UNDEBUG`, including Release builds and the LittleFS C objects.
Archive/record fixtures retain `-O2` and `-fno-sanitize-recover=all`. LittleFS C
objects retain their C99 warnings, optimization and UBSan/bounds flags without
adding `-Werror` to vendor code. CTest sets `UBSAN_OPTIONS=halt_on_error=1` and
`ASAN_OPTIONS=halt_on_error=1`.

`ATLAS_ENABLE_SANITIZERS` defaults to On. Turning it Off is an explicit diagnostic
configuration, not sanitizer-parity evidence. The Linux-only `-no-pie` clock
linker flag is omitted on macOS because Apple Clang rejects it; the test and both
sanitizers remain enabled. Original GCC/Linux recipes remain available unchanged.

Only `atlas_test_storage` sees `firmware/tests/fakes/nvs.h`. Fake SDK headers do
not enter another target, and no framework include directory is added globally.
The record fixture formats an in-memory synthetic filesystem, not a physical
card or the phone's data. These tests do not establish device power, timing or
carrier behavior.

## Isolated Linux runner on a Mac

The optional [test-tool Dockerfile](../tools/native/Dockerfile) pins GCC 15.2.0
by image digest, CMake/CTest 3.31.6 and Ninja 1.12.1 package versions. Its image
contains tools only, with no project source. Building the image downloads public
packages. Starting Docker Desktop is a separate local service action; use an
already running, verified local Docker context.

Set `atlas_lfs_src` to an extracted, verified dependency as above. The default
configure's `build/native/_deps/atlas_littlefs-src` is also suitable if present.

```bash
atlas_lfs_src="/absolute/path/to/littlefs-2.9.3"
mkdir -p build/linux
docker build --tag jstn-os-native-check:003-03 tools/native
docker run --rm --network none --user "$(id -u):$(id -g)" \
  --mount "type=bind,source=$PWD,target=/src,readonly" \
  --mount "type=bind,source=$PWD/build/linux,target=/work" \
  --mount "type=bind,source=$atlas_lfs_src,target=/deps,readonly" \
  jstn-os-native-check:003-03 bash -c '
    set -e
    cmake -S /src -B /work -G Ninja -DCMAKE_BUILD_TYPE=Debug \
      -DATLAS_LITTLEFS_SOURCE_DIR=/deps
    cmake --build /work --parallel 4
    ctest --test-dir /work --output-on-failure --parallel 4
  '
```

The validation run uses a Linux ARM64 container in Docker Desktop's local VM.
That is Linux execution, not physical Pi acceptance or native x86-64 hardware
evidence. No ports, privileged mode, device mappings, or application service are
needed. Containers remove themselves after completion. The native Linux command
sequence at the top of this guide works without Docker on a supported Linux
development machine.

See [headless runtime](headless-runtime.md) for shared app controllers, diagnostics and private restart checks.

003-18/19 add viewport and operation trace tests. The graph checks 27 pins, including paint, viewport and snapshot lifetime. [Presentation](presentation.md).
