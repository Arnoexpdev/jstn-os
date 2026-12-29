# CST66xx touch ownership

003-12 separates the existing touch protocol without changing
`touch::setup/read(Point&, bool&)`. [Point](../firmware/src/os/hal/touch.h) is the
unchanged neutral DTO; [platform/touch.h](../firmware/src/platform/touch.h) forwards
it and retains the existing function declarations.

[report.h](../firmware/src/drivers/cst66xx/report.h) owns bounded, pure decoding:
4-byte header, up to five 5-byte contacts, little-endian checksum seeded 0x55,
header marker 0xff, key-prefix skipping, 12-bit coordinates and first valid active
finger. Failure leaves both outputs unchanged; a valid inactive/out-of-bounds
report clears active while retaining the caller's point. Nonzero activity nibbles
retain their old meaning; no gestures, clipping, scaling or release reinterpretation.

[protocol.h](../firmware/src/drivers/cst66xx/protocol.h) wraps the existing static
Wire-compatible operations. Register addresses are sent as four big-endian bytes.
Initialization preserves the ignored first low-power-bus write, delay 1 ms, all
subsequent writes, repeated-start 50-byte information read and two 0xca signatures.
Read preserves repeated-start 9-byte prefix, optional continuation, checksum before
ACK and output mutation only after successful ACK/validation. Invalid contact
count/short continuation still attempt ACK; failed initial register/prefix read
returns without ACK. Write-count return remains ignored, request count must match,
and byte-read conversion/error limits remain as before. No new bus owner, virtual
transport, generic I2C framework, lock, thread or dependency.

[Board configuration](../firmware/src/boards/t-deck-pro/touch.h) supplies address
0x1a and the existing 240x320 display bounds. Controller-reported size is logged
only; it does not resize the UI. [The ESP wrapper](../firmware/src/platform/touch.cpp)
retains reset GPIO 38/LOW 10 ms/HIGH, IRQ 12 pull-up, 50 ms startup delay, serial
information log, FALLING attachment, available and volatile pending flags.
ISR only sets pending. The original flag/line guard and clear-before-IO order are
unchanged, including pending arrivals/coalescing races and repeated setup behavior.
A failed repeated setup does not clear previously available state. D09 remains
open; this extraction does not claim an edge-loss correction. main, pins,
profile/dependency selection and keyboard binding remain unchanged.

## Verification and limits

[Touch.cmake](../cmake/Touch.cmake) adds two ASan/UBSan/bounds CTest entries.
`touch_protocol` compiles pure decoder/static protocol with a synthetic Port and
viewport, without SDK/board includes. It checks a known checksum fixture, every
short prefix and one-byte corruption, all 256 contact-count flags, all 4096 values
on each coordinate axis, all 16 activity nibbles, key skipping/first valid contact,
init/register/stop ordering and configured bounds. The pure decoder accepts a
bounded complete payload (minimum 4 bytes for zero contacts); hardware still
always requests the original 9-byte prefix.

`touch_adapter` compiles the actual ESP wrapper with target-private Wire/Arduino
fakes. Eleven traces captured from the original source match exact transactions,
GPIO/delay/attach/log calls and outputs: setup/info failures, ignored initial/short
write returns, coordinates/release/keys/multiple contacts, malformed counts,
checksum/marker/short-read/ACK failures, line fallback, ISR silence and arrival
races. [Reference hashes](../tools/native/fixtures/touch.json) identify old source.
Fakes do not establish physical I2C/IRQ/e-paper-BUSY behavior or responsiveness.

`atlas_touch_input` and `atlas_cst66xx` own three neutral headers; standalone
compiler/dependency checks enforce SDK isolation. The board configuration has its
own board-only header compilation.
