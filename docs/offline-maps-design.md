# Design of Bengaluru offline Maps

The [Home menu](version-4-ad-hoc-mobile-improvements/home.md) combines Maps and USB Gadget.
Use synthetic positions for tests. Live GPS guidance needs a field trial.

Select a personal name or mark a destination to get an offline road route
from GPS. A map update must never move a saved destination.
The [user and build guide](offline-maps.md) covers controls and installation.
This document records the implementation choices and test limits for review.

## Components and data flow

```text
Computer       OSM extract -> build.py -> verified BLR.MAP -> manual SD transfer
                                                     |
T-Deck Pro     GNSS -> GGA parser -> Maps service    |  read only
                                          |          v
                internal pin store <-> controller -> map worker
                                          ^          |
                                          +-- result-+
                                          |
                                   shell frame snapshot -> e-paper

Linux preview  fixed test position + local BLR.MAP -> same controller and engine
```

| Component | Responsibility |
| --- | --- |
| [Model](../firmware/src/maps/model.h) | Screens, typed input, selection, stable pin IDs, coordinate changes and requests. |
| [Service](../firmware/src/maps/service.h) | Stage storage operations, assess fix age, request work and accept current results. |
| [Engine](../firmware/src/maps/engine.h) | Check data pages, search local names, calculate a route and rasterize the current viewport. |
| [View](../firmware/src/maps/view.h) | Draw controls, saved markers, route, distances and feedback from the captured state. |
| [Board adapter](../firmware/src/platform/maps.cpp) | Supply GPS, read the card, schedule work and manage cancellation. |
| [Host adapter](../tools/native/map_preview.h) | Read an absolute package path and an optional explicitly labelled simulated fix. |
| [Builder](../tools/maps/build.py) | Convert a dated area to a read-only spatial index, road graph, drawing data and names. |

[Home](../firmware/src/shell/shell.cpp) appends Maps after Notes. The other
five app indexes are unchanged. [Runtime](../firmware/src/os/runtime.h)
stops draining input on a pending storage action. It services the action
once and can render the result before handling the next edit. The frame
queue captures a 224 × 144 one-bit bitmap (4,032 bytes) plus value data.
Map feedback pointers refer only to literals. The renderer never reads the
card or owns a route graph. Large state resets construct in place to avoid
a temporary copy on the ESP stack.

## Pin identity and storage

The existing [blob port](legacy-blob-port.md) stores one 812-byte record
under `map_pins_v1` in NVS namespace `atlas001` on the board. Linux uses its
private blob directory. The version is in the key. The format uses the
little-endian layouts of the current targets.

| Bytes | Field |
| --- | --- |
| 0–7 | Next ID and active count as two unsigned 32-bit integers. |
| 8–807 | 20 slots of 40 bytes. Each holds signed 32-bit WGS84 longitude and latitude in millionths of a degree, a 32-bit ID and a zero-terminated 28-byte ASCII name. |
| 808–811 | CRC-32 over the first 808 bytes. |

Names can repeat. IDs grow across deletes and stay unchanged on rename.
A missing record means a new list. Bad length, checksum, coordinate, active
name or ID order disables edits to avoid replacing damaged data. An edit is
made to a copy and published to the visible list only after the provider
accepts it. Capacity and name length are fixed to bound storage and screen
space. Deletion compacts slots and clears the unused tail. This is local
storage without an encryption or secure-erasure guarantee.

The city package never holds personal pins. The live fix, destination and
route are transient. The app records no trail, sends no position and makes
no network calls. Replacing or removing the card preserves the list.
Losing or erasing phone storage can lose the pins.

## Area format and build policy

The laptop does the expensive OSM parsing and indexing. The retained
44,880,549-byte PBF has over a million distinct highway nodes. Even a
minimal eight bytes per node would use about 7.9 MiB before connectivity.
Instead, the engine reads small indexed sections as needed.

`ATLMAP02` uses little-endian fixed-width records. Each physical 4,096-byte
page carries 4,092 payload bytes and a four-byte CRC-32 of that payload.
The last payload is zero-padded. All offsets in the engine refer to the
logical payload stream. Records can cross pages. The builder reads back
every page of a staged file before replacing the previous local package.
The reader checks only pages it uses. CRC detects accidental damage. It
does not authenticate a map.

| Section in order | Record size | Contents |
| --- | --- | --- |
| Header | 60 | Magic, source date, west/south/east/north, columns, rows and six section counts. |
| Cells | 12 | First node, stroke and polygon vertex indexes, plus one terminal record. Cells run west to east, then south to north. |
| Nodes | 20 | Position, first outgoing arc and rule, and two 16-bit counts. |
| Directed arcs | 12 | Destination node, local way ID, rounded-up metres. |
| Turn rules | 12 | Incoming way, outgoing way and an only-turn flag. |
| Strokes | 20 | Two endpoints, style in the low byte and optional one-based name index in the upper bits. |
| Names | 64 | Position, 40-byte display name and 16-byte category, sorted by case-folded ASCII name. |
| Park vertices | 12 | Position and flags for entrance and polygon end. A cell holds whole intersecting candidate outlines. |

Cells span 0.005° in each direction. The default area is 100 by 100 cells.
West and south are inclusive. East and north are exclusive. The reader
limits dimensions to 200 cells per axis and validates counts, ranges,
record indexes and string termination before use. The local projection uses
0.108 m per longitude unit and 0.111 m per latitude unit. Use near Bengaluru
only. The displayed date comes from the builder's explicit source date.

Name lookup uses binary search followed by a prefix scan, four entries per
page. Names come from labelled nodes and representative way vertices.
English, default, alternate and short names are considered. Non-ASCII
characters are stripped. These records can be aliases or multiple features
at one location. A result centres the map for correction before routing or saving.
There is no dependency on remote geocoding or the map's object IDs.

## Road selection and navigation

**Navigate** and the **N** key capture the current map centre in a temporary
destination before the service recentres the route view on GPS. An unmodified
search result keeps its name. Moving the marker changes the trip label to
**Marked location**. This action does not invoke pin storage and remains
available when the list is full or unavailable. The existing saved-place
and direct paths share the same GPS freshness, movement and routing checks.
Stopping a direct trip restores the destination and zoom, including while
waiting for GPS. Stopping a saved trip returns to Saved Places.

1. The builder keeps recognized public motor-road classes and their links.
   It omits pedestrian routes, steps, tracks, construction, parking aisles
   and driveways. Dashed paths and railways can still be drawn as context.
   It breaks connections at mapped barrier nodes and excluded access points.
   It rejects unsupported access values and common conditional access tags.
   One-way, reverse one-way and roundabout direction become directed arcs.
2. Short, nearly straight runs can be collapsed while preserving junctions
   and turn nodes. For supported single-via-node restrictions the search
   tracks the incoming way at the junction and enforces forbidden and
   only-turn exits. Via-way cases exclude their source way conservatively.
   Some conditional rules are applied unconditionally. These choices can
   remove valid roads. Incomplete relations, exceptions and complex time or
   vehicle rules can still be missed. This is a single approximate profile.
3. Both trip coordinates must be in the area. For a pin inside an indexed,
   closed park outline, try the closest mapped eligible gate. Otherwise use
   the pin itself. Match each end to a nearby road node within about 100 m.
   This can select the wrong side of a divided road or wall. A missing or
   disconnected approach produces an error. Alternative gates and road
   segments are not exhaustively searched. The original pin is unchanged.
4. Weighted A* orders candidates by road metres plus twice the straight-line
   estimate. This trades shortest-path guarantees for fewer visited nodes.
   Ordinary A* hit the visit limit on the airport sample. The route buffer
   keeps the reversed parent chain. A heavy line with a white border follows
   the graph, with a destination mark when in view and a distinct pin gap.
   The next left or right hint comes from the first bend over about 45°.
   There are no lane, street-name or automatic arrival announcements.
5. The service starts once a valid fix is less than five seconds old. It
   recomputes after at least 18 m of movement and four seconds since the last
   request. During refresh the previous map is marked as updating. A stale
   fix cancels pending work and returns to waiting with the pin selected.
   Back cancels navigation. Call controls and the shade defer foreground
   route processing. Returning can resume the selected trip.

## T-Deck Pro binding and resource budget

Only [t-deck-pro-maps](../firmware/products/t-deck-pro/profiles.ini) opts
into the GPS and SD adapter. It inherits USB Gadget and the keyboard-wake LittleFS layout,
selects QSPI PSRAM and reuses the [SD initialization adjustment](../firmware/scripts/storage_probe_sd.py).
The original 19 profiles keep their build settings. Their shared Home and
pin UI also grow, so earlier memory measurements need repeating.

The [board header](../firmware/src/boards/t-deck-pro/board.h) uses GPS
enable 39, RX 44 and TX 43 from the [LilyGO T-Deck Pro guide](https://wiki.lilygo.cc/products/t-deck-series/t-deck-pro/quick-start).
The adapter enables GPS while Maps is open, uses Serial2 independently of
the modem and tries 38400 and 9600 baud at five-second intervals until a
valid GGA sentence arrives. The [parser](../firmware/src/maps/nmea.h)
checks checksums and coordinates, accepts fix qualities 1, 2, 4 and 5,
and revokes invalid fixes. Age is elapsed time since receipt. Satellite
count and freshness do not establish positional accuracy.

The worker starts on demand on core 0, priority 1, with an 8 KiB stack and
one overwriteable job slot. Each request has a serial and the worker uses a
generation counter so cancelled results cannot replace newer ones. Polling
never waits on the worker's mutex. Power quiescence checks for unfinished
work. The worker mounts FAT without formatting, opens `/atlasmap/BLR.MAP`
read-only, yields every 16 page reads and closes and unmounts after each
job. The card root file is `BLR.MAP`. See [shared SPI ownership](buses.md).
Desktop requests run synchronously and cannot establish device latency.

A single 4,489,216-byte PSRAM allocation holds 131,072 visit slots, a heap
of slot indexes, 192 cached pages and 4,096 route points. It is retained
for reuse. Search stops above 98,304 distinct states or 4,096 path points.
Allocation, queue and search limits give an explicit failure. Static RAM
reported at link time excludes the runtime allocation and worker stack.

## Verification

Run the [native tests](native-tests.md) and filter with
`ctest --test-dir build/native -R 'offline_maps|maps_gadget_runtime' --output-on-failure`.
The fixture generates map data locally. For a manual trial, use the
[Linux preview](offline-maps.md#try-the-linux-preview) and a separate map package.
Check lost fixes, cancellation, pin persistence after restarting and card errors.
Use real routes only after reviewing the [navigation limits](offline-maps.md).
