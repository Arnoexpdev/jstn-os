# Shared painting and ESP presentation

The shell paints one logical page through a C++11 canvas supplied by the caller.
The painter uses cursor, text size, text color, print, byte write, horizontal
line, filled circle, rectangle, filled rectangle and screen fill operations.
The ESP adapter passes the GxEPD2 canvas directly. The panel library owns text
conversion, clipping and page buffering. The trace test records operation
arguments before rasterization. Pixel parity belongs to 003-20.

The Maps firmware supplies the [Chat and internet screens](version-4-ad-hoc-mobile-improvements/chat.md).
The shared painter receives one visible conversation page and recent titles.
Chat shows the selected provider at the top. The same two choices appear
under Settings → AI. The provider selector displays the current choice
separately from keyboard focus, and the USB screens name the affected key.
Switching clears the displayed thread and loads the new provider's titles.
The unsent draft stays in Chat until the user sends or discards it.
A disconnected Wi-Fi icon distinguishes radio power from association, and
the mobile data indicator follows the on-demand session. The `internet`
fixture renders these screens separately from the baseline raster set.

The [Wi-Fi editor](version-4-ad-hoc-mobile-improvements/wifi.md)
uses a large caret and single line through 16 characters, then two
32-column lines. The private draft stays with the board. Only an explicit
**Show** copies current text for drawing. Call, terminal and status-only
snapshots hide it. A cancelled or consumed queue slot and the panel worker
after drawing clear the temporary preview. Saved passwords never populate
the display model.

The presenter starts a full or partial frame and repeats paint for each panel
page. Status-only refresh uses the existing 32-unit strip. The panel worker
owns display setup, mailbox locking, active snapshot, BUSY observation, power-off
and completion. It checks the terminal deadline before and after presentation.
The task stack is 4096 bytes. The existing power and display recovery logic
continues to consume completion IDs and results.

- [Shared painter](../firmware/src/shell/paint.h)
- [Capabilities and viewport](../firmware/src/shell/viewport.h)
- [ESP presenter](../firmware/src/platform/presenter.cpp)
- [ESP panel worker](../firmware/src/platform/panel_worker.cpp)

## Status bar

The [status painter](../firmware/src/shell/status_view.h) draws from
[`StatusSnapshot`](../firmware/src/shell/status.h) in the same 240×32
logical strip on both presenters. The divider stays at y=30. Fixed positions
reserve space for one line of time, unread envelope, fixture label, cellular bars,
radio icons and up to three percentage digits plus a gauge. Each icon uses
integer rectangles and fixed masks. [Status updates](../firmware/src/shell/status.cpp)
still determine when the strip changes. Serial diagnostics and the headless
harness keep the two-line text formatter. See [indicator meanings](../firmware/README.md#status-bar).

## Mobile Settings

The [Settings painter](../firmware/src/shell/settings_view.h) draws six
16-pixel icons and inverts the selected label and icon together. Menu rows
start at y=77, with 32-pixel hits every 37 pixels. The [shell](../firmware/src/shell/shell.cpp)
retains Settings as the active app when entering a child or a diagnostic test.
The clock and its date share one reading. A date correction leaves the
time-only strip pixels unchanged. Date & Time and the open shade refresh
their bodies when the date changes.
Read the [mobile guide](version-4-ad-hoc-mobile-improvements/README.md)
for the controls, example frames and installation evidence.

## Notification shade

The [shade painter](../firmware/src/shell/shade_view.h) covers the current
page below the strip. A change of surface invalidates old touch events
through the same frame acknowledgement used for calls. A drag across the
bar retains its initial press. The shade never acknowledges covered texts.
The overlay repaints on changes to the count even when the envelope stays
visible. Power remembers the underlying page and returns to the shade on
Back. Call and terminal frames have priority.
[Layout and controls](version-4-ad-hoc-mobile-improvements/notification-shade.md)

## Sleep and shutdown faces

The [power coordinator](../firmware/src/os/power_coordinator.h) requests one
random value from the [ESP power port](../firmware/src/platform/power_port.inc)
after the supply, keyboard and radio checks applicable to the request.
It maps the value to Pip, Alpine or Orbit before submitting the frame.
Each request is independent, including automatic return to sleep after SMS.
Repeats are possible. No timer, storage write or theme setting is involved.

The [frame snapshot](../firmware/src/shell/render_queue.h) copies the face
with shell state. The [face painter](../firmware/src/shell/power_view.h)
draws that choice on every panel page. It reads constant horizontal runs
directly from flash on the ESP. Sleep uses rows 32–319 below the existing
status strip and still gives a foreground call priority. Shutdown paints
the whole screen from static art, even if a message or call was visible.
The USB restart hint remains readable after cutoff.

The six [source masks](../assets/power/) are raw P4 PBMs with a two-line
header and no comments. Sleep is 240×288 and shutdown is 240×320. The
instructions are part of each mask, with shared rows stored once. Keep
the Enter then Space sequence, four-second limit and USB instruction
legible when changing the art. The small lettering uses the project's
[Adafruit GFX font](../tools/native/raster/Adafruit-LICENSE.txt).
Run `python3 tools/native/power_art.py --write` after editing a mask.
Review the renderings and update the pixel and operation references as
needed. The `power_art` test checks the generated header using Python's
standard library. No decoder or extra framebuffer is needed on the device.

## Call screens

The [call painter](../firmware/src/shell/call_view.h) replaces the body
under the shared strip. It uses one black or outlined button per ringing
action and a lock with a keyboard hint in every other live state. The
avatar shows first and last initials, a silhouette, a question mark or
a padlock. The identity occupies one or two centered rows with room for
32 name characters or 20 phone characters. The snapshot owns the live
number and contact book. The renderer reads neither storage nor the modem.

The [shell](../firmware/src/shell/shell.cpp) accepts fresh presses at
x=12–113 or 126–227, y=216–283 inclusive. The gap and margins are inert.
Enter and Backspace share the same action queue. The shell consumes all
other input over the foreground app. A control change advances a generation
carried by the [frame](../firmware/src/shell/render_queue.h) and queued
input. A successful, current, nonterminal body completion arms the
visible controls. A failed display update gets one full retry for that
generation on ESP. An identity-only redraw preserves the same hit areas.
The previous app regains touch after its own presentation. A held finger
must lift before the next action. See [modem behavior](modem-transport.md#live-caller-identity).

## Coordinates and lifetime

Capabilities supply display width, height, type and input availability.
The T-Deck reports 240 by 320 e-paper. A host can fit a logical extent into a
drawable extent, use forward coordinates for drawing and inverse coordinates for
hit testing. The transform centers the fitted area and rejects pointer events
in the surrounding bars. The tests cover 800 by 480 and 720 by 1280 outputs,
including all seven Home entries and six Settings rows. Each Home target is 32 pixels high on a 42-pixel pitch.

Each mailbox snapshot owns the history and copies transient power, contact,
time and compose feedback. Phone, Notes and message feedback pointers currently refer
only to string literals or null. Any new caller supplying temporary text must
provide snapshot-owned storage first.

A Messages frame carries up to three visible unread IDs. Only the completed
body frame can acknowledge them. Coalesced, failed, status-only, call overlay
and terminal frames leave them unread. The controller applies read changes
on the main loop. See [Messages](messages.md).

## Verification

Run `ctest --test-dir build/native -R 'view_trace|viewport|render_queue|bus_' --output-on-failure`.
The operation reference covers Home selection, app screens,
error feedback, calls and shutdown. The alternate mode check reads the LCD
descriptor. Physical ghosting, BUSY timing, stack high-water and bus coexistence
are separate hardware checks. Preserve an app backup that matches the device layout.

## Logical host framebuffer

The host-only `atlas_framebuffer` library paints the shared shell into packed
monochrome rows (MSB first, black set). Pass logical and native extents to
`raster::Framebuffer`. The reference layout fits the logical surface, then
the surface fits the native drawable. Use `viewport()` for the outer fit,
`nativeWidth()` and `nativeHeight()` for actual drawable metrics, and
`toReference()` for pointer coordinates. Both sets of bars reject input.
Supply the product's capabilities to the painter explicitly.

A successful render acknowledges the request ID in memory. A zero drawable
fails with the same ID. First frame, full and terminal requests repaint the
surface. Subsequent status-only requests preserve the body below reference
row 31. Hardware refresh policy stays with the ESP worker. A future window
must acknowledge its own presentation separately.

Run `ctest --test-dir build/native -R 'pixels|view_trace' --output-on-failure`.
For visual review, from `build/native` run
`python3 ../../tools/native/check_pixels.py ./atlas_pixels --export`.
The test writes expected, actual and XOR PBMs under `pixel-review/` on
mismatch or explicit export. Black XOR pixels identify differences.

The 136-frame gzip fixture concatenates 9600-byte images in `pixelCases`
order followed by `primitives`. The original independent reference used Adafruit
GFX 1.11.10 GFXcanvas1 at 240×320, the shared painter, e-paper capabilities
with both inputs false, and a host Print shim for decimal and byte output.
Invert each canvas buffer byte for PBM polarity. The classic font table
comes from that version's glcdfont.c under the
[Adafruit license](../tools/native/raster/Adafruit-LICENSE.txt).
The OpenStreetMap attribution update changes only the text at (12, 266)
in zero-based menu frames 11 and 34. The [Maps test](../tools/native/maps_test.cpp)
also covers credits during browsing and navigation.
Both [scrolling views](version-4-ad-hoc-mobile-improvements/home.md)
share the **Home** heading from `shell::pageName`. The seventh entry
opens Extras. Frames 85–95 cover the Dice-only menu, both USB menu
selections, Gadget, the unrolled die and all six results.
Six reviewed Notes frames cover empty and unavailable storage, the title list,
detail, editor and delete confirmation. The Messages revision replaces 11
previous views and adds nine rendered examples of a threaded exchange.
That Messages update preserved the other 59 frames of the 70-frame corpus.
The icon update preserves all pixels below row 31 of those 79 frames.
Ten new [Home examples](../tools/native/pixel_cases.h) cover zero through
five bars, missing readings, service loss, radio power, unread SMS, DEMO,
charging, idle, full and the low threshold. The [pixel test](../tools/native/pixels.cpp)
compares partial refreshes with fresh renders for every percentage and
charge state, including an unavailable level.
The call revision preserves 86 non-call frames, updates three call error
examples and adds 13 frames covering identity, long text, ringing actions,
pending commands, dialing, active and held calls. The shell suite exercises
all 76,800 touch locations per tested state.
The power face revision updates four earlier power frames and adds the
six illustrated screens. The other 98 frames stay byte-identical. The
pixel test also checks repeat painting, unread strip changes, foreground
calls and a data-free shutdown. The coordinator and render queue tests
check selection timing and ownership across delayed completion.
The mobile revision replaces the two former tool entries on Home with
nested pages. Twelve [mobile examples](../tools/native/view_cases.h) cover
the new routes, network date, unavailable readings and failure feedback.
The original 108 images become 114 including the primitives frame.
The shade revision adds six frames for 120 total and 80 drawing traces.
The pixel test checks that date-only corrections leave the strip alone
and change the open shade. The original 114 frames retain their other
status symbols pixel for pixel.
No Arduino or window dependency is required for these CTests.

See the [Linux desktop preview](desktop-preview.md) for SDL2 build, input and verification.
