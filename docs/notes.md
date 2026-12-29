# Local Notes

[Home controls and editing](../firmware/README.md#notes) work through the
shared shell. [Notes state](../firmware/src/apps/notes.h) owns a title index
and one editable draft. Frames copy both by value. The [view](../firmware/src/apps/notes_view.h)
shares field bounds and line breaks with hit testing. Internal screens keep the
same app generation. Leaving the app clears the in-memory index and draft.

## Persistence

Opening Notes requests an index scan. Opening a title reads that note again.
The [runtime](../firmware/src/os/runtime.h) stops draining input at each load,
open, save or delete request, then invokes the [store](../firmware/src/apps/notes_store.h)
before rendering. Typing only changes the draft. The list changes after the
provider accepts a write. A failed save keeps the draft for retry. A failed
delete keeps the confirmation open. Reopen Notes to retry a failed scan.

Each slot uses a separate blob key from `note_v1_0` through `note_v1_9`.
The T-Deck uses the existing shared NVS namespace. Linux uses the configured
[private blob directory](private-storage.md). There is no sync or encryption.
Each saved value is 352 bytes, with a zero-padded 31-byte title and 321-byte
body, both NUL-terminated. Text is printable ASCII with LF allowed in bodies.
A missing key or one zero byte marks an empty slot. Deletion replaces the
value with that marker and provides no secure erase guarantee. Slot order
determines list order. New notes reuse the first free slot.

A read failure, invalid size, missing terminator, blank title, unsupported
character or overlong layout makes the index unavailable to prevent accidental
replacement. Other applications keep their own storage keys.

## Verification

Run `ctest --test-dir build/native -R 'notes|headless_restart|pixels|view_trace|viewport' --output-on-failure`
after the [native build](native-tests.md). The memory fixture checks touch,
keyboard, validation, capacity, paging, slot reuse, cancellation and storage
failures. The headless test reopens private files across processes. The
[desktop test](desktop-preview.md) drives the SDL window through X11.
