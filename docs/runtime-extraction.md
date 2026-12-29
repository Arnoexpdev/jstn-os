# Shared cooperative runtime

[The shared runtime](../firmware/src/os/runtime.h) moves the original startup and tick
algorithm into [os/runtime.h](../firmware/src/os/runtime.h). Arduino setup/loop
instantiate that same code through
[NativeRuntimeBinding](../firmware/src/platform/runtime_binding.h).

The tick owns quiesce and SMS resleep. The [power coordinator](../firmware/src/os/power_coordinator.h)
checks terminal completion, restores radios and schedules standby service.
The [ESP binding](../firmware/src/platform/power_port.inc) owns the retained
marker and diagnostics. The [suspend loop](../firmware/src/power/suspend.h)
uses native key, timer, sleep and cleanup operations. Linux refuses system
power actions before frame submission.

The [standby correction](native-tests.md#sleep-and-keypad-regression-checks) uses the input
dispatcher's original touch edge throughout the terminal frame. Each
power request gets its own 15-second wait. The T-Deck loop checks keypad
health before dispatch. Suspend checks it between polls, retries transient
sleep rejections and returns to Power after eight consecutive rejections
or loss of the keypad. A completed sleep interval resets the rejection
count. A call or newly saved SMS still takes priority over normal polling.

The binding supplies static accessors to existing state and compile-time hooks
for time, native input, initialization, services and observations. There is no
vtable, heap allocation, new task, full-state copy or alternate OS loop. Independent
64-bit monotonic milliseconds and wrapping 32-bit native milliseconds/sample
state remain distinct. One OS instance per binding specialization preserves the
original singleton and tick-local SMS notice counters. This is not a multi-instance
runtime API. Hook types and helpers must live as long as the OS callbacks.

Existing ATLAS profile branches remain in the shared header. The component has no
Arduino/ESP includes, but remains an explicit transition because it uses the
existing shell/app composition; 003-15 owns that remaining coupling. The original extraction preserved rendering,
modem/AT, scheduler bounds, power decisions and data formats. The [headless executable](headless-runtime.md) now binds this runtime to synthetic input and private storage.

## Execution and replay

[extract_runtime_fixtures.py](../tools/native/extract_runtime_fixtures.py) resolves
all 16 main profiles from the product INI without PlatformIO/SDK dependencies,
and extracts the current entry wrappers verbatim. Its profile definitions are
checked against the previously resolved PlatformIO inventory during this task.
[runtime_replay.cpp](../tools/native/runtime_replay.cpp) links those wrappers to
actual shared runtime, shell, dispatcher and domain/services with private native
hooks. SDK storage/mount, modem and renderer hook internals are simulated.

Before editing firmware, 195 original setup/loop executions were frozen. A later
extension uses the verified archived original main.cpp to establish 330 reference
executions (22 scenarios × 15 profiles), including 32-bit clock wrap, USB power
refusal, quiesce waiting/ready/timeout, bounded key/touch draining, expired input
resync, terminal frames, call cancellation, SMS refresh failure, time apply and
standby expiry. The checked-in
[trace digests](../tools/native/fixtures/runtime.json) detect ordering/output/state
changes. The verifier never regenerates expectations. Assertions also check
input bounds, resync and power state. Existing shell/service/render/power suites
cover their implementations; the native hooks do not prove electrical timing,
FreeRTOS concurrency, radio outcomes or real persistence.

Startup, input/services and frame/power scheduling were extracted in sequence,
with replay results and intermediate source retained before advancing. The final
header contains one start and one tick body. Tests instantiate all main profile
branches without SDK headers. Four probe entrypoints remain separate. The native
component graph owns and pins the shared header; no SDK include exception added.
