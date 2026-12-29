# Native board buses and ownership

003-13 makes the existing bus binding explicit, preserving current startup sites,
SDK objects, ordering, transaction boundaries and panel workflow.

## Board configuration and I2C

[Board buses](../firmware/src/boards/t-deck-pro/buses.h) owns SDA 13/SCL 14 through
the existing pin header, timeout 25 ms, gauge 0x55/charger 0x6b and independent current
panel/card clocks 2 MHz. Keyboard 0x34 and touch 0x1a remain in their board layouts.
`initializeI2c` is called once in each selected main/input/cellular entrypoint,
exactly where the original begin/timeout pair ran. Its begin result remains
ignored and no setClock/retry/reinitialization policy is added. Main device order
and all following startup code remain unchanged; the storage probe does not
initialize I2C.

[Native I2C binding](../firmware/src/platform/i2c_bus.h) returns the same shared
Wire object. Keyboard gives its address to the pinned Adafruit library; touch
inherits only its existing static byte/register operations and keeps native delay/
ISR/reset handling. Power keeps the original read/write algorithms using this
binding and board-supplied device addresses. Repeated-start/STOP, short-request/
NACK/error behavior, byte conversion and write-count limitations remain. There
is no new bus, object, generic virtual HAL, thread, mutex or implicit fallback.
Single-loop ownership and the SDK's existing transaction lock remain necessary;
ISR does no I2C and no operation may interleave a compound register transaction.

## Shared SPI and panel lifecycle

`initializeSharedSpi` deasserts LoRa CS/reset, SD CS and display CS in the original
pinMode-then-HIGH order, then calls configured SPI.begin(36,47,33,34). The display
still selects 2 MHz/MSBFIRST/MODE0 and resets the panel at its original setup site.
Production/storage profiles run it in the existing renderer worker; input probe
runs it synchronously. No early main-thread SPI initialization or cross-thread
startup relocation is introduced. [render_worker.cpp](../firmware/src/platform/panel_worker.cpp)
and display BUSY/frame/recovery bodies are unchanged.

There is one project-owned configured SPI begin site. Pinned GxEPD2 init/recovery
also invokes SPI.begin() internally; pinned SPIClass returns when already started.
Those vendor calls are retained. A literal single SDK begin invocation is not
claimed. Further panel startup relocation remains 003-19, as permitted by this
card; runtime races/electrical ordering are not inferred solved by this move.

[spi::Lease](../firmware/src/os/hal/spi_lease.h) is the existing noncopyable
beginTransaction/endTransaction scope, relocated without changing its body.
[Probe helpers](../firmware/src/os/storage/probe.h) retain erased detection,
128-sector ReadBurst and the old storage_probe::BusLease alias. The old platform
header forwards; the host probe test now includes neutral helpers, removing the
last native-test platform include allowance.

The actual raw/FAT probe release, CMD0, initialization and read-sector function
bodies are unchanged. SDK ff_sd_initialize/raw reads own their locks; never wrap
them in another lease. SD uninit does not own a lock and retains the explicit
lease and CS-HIGH-before-release. Manual CMD0 retains its lease, idle clocks,
CS-low command, bounded reply and trailing clock. FAT detach/unmount precede the
uninit lease. No whole-page/BUSY lease, nested SDK lock, SD production write,
archive enablement or LoRa driver is added. SDK internal CS edges and real
coexistence timing still require physical checks.

The [Maps adapter](../firmware/src/platform/maps.cpp) adds a separate
read-only FAT consumer on the experimental Maps profile. It uses the existing
SPI instance and card clock, lets the SDK lock reads and releases the drive
under a transaction after unmounting. The [Maps test plan](offline-maps-design.md)
includes simultaneous panel refresh and card access on the physical board.

## Verification and limits

[Buses.cmake](../cmake/Buses.cmake) adds five ASan/UBSan/bounds entries. Four exact
old-source traces cover actual entrypoint bus fragments/display, actual power
register calls, and actual source-extracted raw/FAT SD functions combined with
panel startup. Fakes assert no nested transaction and no overlapping application CS-low
states; display operations/BUSY callback boundary stay outside an enclosing lease.
The fifth tests scope exit, early return, exception unwind and noncopyability.
[Trace references](../tools/native/fixtures/buses.json) were captured before edits.

Extraction compiles actual functions, not a maintained second runtime. Fake SDK
headers are target-private. SDK lock models are simulated; pinned vendor source
hashes/checks separately record its ownership/idempotence. These tests do not
measure FreeRTOS races, physical BUSY/CS/current, card removal or live coexistence.

## Gauge, charger and radio bindings

The [gauge driver](../firmware/src/power/gauge.h) borrows the product bus and
addresses from [power_board](../firmware/src/platform/power_board.cpp).
Each read selects the register, uses a repeated start and finishes with a
stop. Values are read in this order.

| Device | Register | Result |
| --- | --- | --- |
| Gauge | 0x08 | Little-endian millivolts |
| Gauge | 0x2c | Little-endian percentage |
| Charger | 0x0b | Supply and charge status |
| Charger | 0x11 | Input status |

A transaction failure, short request or missing byte produces an unknown
reading. The existing battery snapshot policy still handles ranges and
thresholds. Shutdown resamples first and refuses external power, an unknown
source or missing voltage. Only an eligible sample reaches the control
read. The existing control write preserves bits in 0x54 and sets 0x20.
A failed transaction returns unavailable. A return after the existing
300 ms wait reports still powered.

The [radio adapter](../firmware/src/radio/adapter.h) applies a requested
state and checks the observed result through the existing radio contract.
Both shutdown attempts run even when Wi-Fi fails. The board retains
Wi-Fi persistence and reconnect suppression and the native BLE lifecycle.
Settings persistence and rollback stay with the existing settings service.

Run `ctest --test-dir build/native -R 'bus_power|gauge_radio|power|settings' --output-on-failure`.
The [fake device tests](../tools/native/devices_test.cpp) enumerate all
256 control values and exercise missing reads, write failures, external
and unknown supply, inconsistent radio reports and BLE errors. No test
performs a physical shutdown or changes wireless settings.
