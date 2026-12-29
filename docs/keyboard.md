# Keyboard protocol and board binding

003-11 separates the existing TCA8418 keyboard behavior without changing the
public `keyboard::setup/read/armWake/takeWakePress/disarmWake` API. The
[compatibility header](../firmware/src/platform/keyboard.h) forwards unchanged
Event/HeldKeys/WakeSequence declarations from the
[neutral input header](../firmware/src/os/hal/keyboard.h).

The [portable driver](../firmware/src/drivers/tca8418/keyboard.h) owns raw FIFO
validation, held state, Alt/Sym state, wake sequence, bounded drain and interrupt
ACK policy. It is a statically bound template: the current consumer's Port supplies
existing vendor calls plus IRQ configuration/observation and milliseconds. There
is no virtual dispatch, generic I2C framework, new thread or second bus owner.
The driver owns its state in one static instance. The T-Deck
[main loop](../firmware/src/main.cpp) checks health before the regular
input poll. Its [sleep adapter](../firmware/src/platform/power_board.cpp)
runs the same check while the foreground loop is suspended.

The [T-Deck Pro layout](../firmware/src/boards/t-deck-pro/keyboard.h) owns address
0x34, 4x10 dimensions, reversed columns, exact hint/plain/symbol tables and Alt 30/
Sym 32 codes. The [ESP wrapper](../firmware/src/platform/keyboard.cpp) retains the
pinned Adafruit TCA8418 1.0.2 instance, shared Wire and board IRQ 15/pull-up/LOW
operations. Static assertions match the seven protocol registers/masks against
the real vendor header. Vendor code still owns I2C register transactions, matrix
configuration and interrupt-disable details. The board binding bounds
the startup drain and checks the matrix after setup. No dependency,
pin or bus change.

## Recovery

The [keypad adapter](../firmware/src/platform/keyboard.cpp) checks the three matrix masks
after setup and once per second on the shared bus, including between
sleep intervals. The vendor reports a zero register value on a failed
read. Two bad matrix samples, a FIFO overrun or failed setup trigger
reinitialization. A successful intervening sample clears a transient fault.
Startup drains at most ten events, clears the interrupt flags and checks
for an empty FIFO. A persistent fault gets one retry per second.

Recovery discards uncertain input and resets held keys, Alt, Sym and the
partial wake sequence. Active Gadget output stops on a fault or recovery.
During standby a successful recovery rearms Enter then Space. If the
interrupt stays low for three sleep attempts, the timer continues polling
the FIFO without keypad GPIO wake until the next session. A failed keypad
recovery returns to Power so touch can still be used.

## Preserved behavior

- Setup short-circuits begin/matrix failure. Success disables interrupts, writes
  GPI_EM1/2/3 zero, flushes and resets held keys. Ordinary setup preserves modifier state.
  Fault recovery starts with an empty driver.
- Read consumes one available event. Codes 1–40 are valid; invalid/GPIO codes return
  false without overwriting the caller Event. Normal repeats still produce events.
  Alt follows press/release; every pressed Sym byte toggles lock, including repeats.
  Alt or symbol lock selects the same symbol table, with no mapping correction.
- Wake drains at most 10 FIFO entries, including invalid entries in that cap.
  Only new held-key edges qualify. Sequence mode uses plain Enter then Space
  strictly within 4000 ms with unsigned wrap; releases/repeats never qualify alone.
  The clock is queried only when a new press needs sequence qualification.
- ACK occurs after drain if any entry was consumed or IRQ remains LOW. There is
  no flush during wake ACK, so later arrivals are not discarded. Arm drains using
  previous state before resetting sequence and enabling KE_IEN; LOW after enable
  disables interrupts and reports false. Disarm disables, drains, clears sequence
  requirements and Alt; symbol lock and held state retain existing behavior.

The vendor's existing primitive return values/error limitations remain. Native
traces model the API boundary, not electrical IRQ timing, I2C NACK/repeated-start
behavior, actual hardware FIFO overflow or typing/wake under load.

## Verification

[Keyboard.cmake](../cmake/Keyboard.cmake) adds `keyboard_protocol` and
`keyboard_adapter` to CTest, preserving C++11/assertions and enabling UBSan/bounds.
The independent protocol executable has a synthetic 2x3 layout and static Port,
with no SDK or physical board include. It checks configured dimensions, register
policy, all 256 bytes, mapping state, repeated Sym, held edges and wake sequence.
The real ESP wrapper compiles separately with target-private fake vendor/Arduino
headers. The ten scenario traces retain all pre-extraction mapping and
wake events. Their setup steps now include bounded FIFO reads, interrupt
clear and matrix verification. The [traces](../tools/native/fixtures/keyboard.json)
cover all 256 raw bytes starting in each of four modifier states, failed setup,
repeat and release, bounded drain, late arrival, ACK, LOW failure and timeout.
The `keyboard_recovery` fixture covers failed startup, transient reads,
lost matrix configuration, overflow, a stuck FIFO and timer wrap.
Physical typing and wake acceptance require the board.

`atlas_keyboard_input` and `atlas_tca8418` own the two neutral headers in the
component manifest. Standalone header checks and actual compiler dependency
checks enforce SDK isolation; the old power-test platform-header allowance is
removed. The board layout gets a separate board-only header compilation.
