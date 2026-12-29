# Shared headless runtime

Build with the [native setup](native-tests.md). The executable runs the same
cooperative start and tick templates as the T-Deck. The input queue, shell,
controllers and storage codecs run in process. Use two existing, separate,
canonical private directories with mode 0700 for synthetic blobs and records.

```sh
cmake --build build/native --target atlas_headless
atlas_fixture=$(mktemp -d)
mkdir -m 700 "$atlas_fixture/blobs" "$atlas_fixture/records"
atlas_fixture=$(cd "$atlas_fixture" && pwd -P)
build/native/atlas_headless "$atlas_fixture/blobs" "$atlas_fixture/records" <<'END'
fixture-sms 1
key enter
key enter
key back
tick
metrics
END
```

Use the same directories to inspect persistence on a subsequent run. Each line
supplies a single event. Input accepts `key enter`, `key back`, a single character
or `tap x y` in the 240 by 320 reference viewport. Key and touch commands generate
press and release ticks. Each tick advances the simulated clock by 10 ms.
`fixture-sms ID` inserts a synthetic incoming message with a nonzero delivery ID.
`fail-frame` fails the next queued frame when polled. The output reports the
current route, selection, record counts and frame outcomes. EOF exits. Invalid
commands and unavailable storage produce a nonzero exit.

The host uses private Files and blob providers, a simulated frame queue and
synthetic input. Both Linux presenters use [unavailable device bindings](../tools/native/unavailable_devices.h)
for modem, voice, radios, battery and system power. Only the headless script
accepts synthetic inbox injection. Use `check-devices` in a fresh session to
verify unavailable states and rejected power operations. It advances two ticks. The metrics
command reports memory as unavailable. Run `ctest --test-dir build/native -R
headless_restart --output-on-failure` to exercise all seven Home routes,
Extras → Dice, six Settings pages, the shade, Power return, Cellular persistence, tap and Back, contact
save, [Notes](notes.md) create/edit/delete across restarts, [conversation](messages.md) restart,
confirmed single-message deletion, paged reading and failed-frame unread retention.

The [offline Maps test](../tools/maps/check.py) uses `ATLAS_MAP` and
`ATLAS_SIM_GPS` as in the [preview](offline-maps.md#try-the-linux-preview).
Use `map-check` with `saved`, `empty`, `waiting`, `route`, `missing` or
`damaged` to assert the current map state without logging coordinates.

## Ownership

The app headers handle settings, time, local notes, contact effects, inbox windows, message
actions, compose completion, Phone requests, Statistics entry and diagnostic
navigation. They share shell state by reference. The native binding owns the
modem, heap collection, storage connection and display. ESP diagnostic collection,
crash handling, frame samples and report cadence live in
`platform/runtime_diagnostics.inc`, included once by main. The portable
`diagnostics/provider.h` formats memory in bytes and collection time in
microseconds. It checks sink capacity before writing and reports short writes.
Existing ESP emissions keep their field order and newline termination.
