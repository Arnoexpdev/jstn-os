# Deterministic headless shell harness

`atlas_shell_harness` is a **shell/service fixture**. It runs the built-in shell
routes and portable services from their canonical firmware paths. It has no
Arduino loop, real modem, panel, Linux device access or graphical toolkit.
The shared OS start/tick executable remains later work in 003-14/17.

## Build and run

Use the prerequisites and offline setup in [native tests](native-tests.md).
From the repository root:

```bash
cmake -S . -B build/native -DCMAKE_BUILD_TYPE=Debug
cmake --build build/native --target atlas_shell_harness --parallel 4
build/native/atlas_shell_harness tools/native/headless/scenarios/routes.atlas
ctest --test-dir build/native -R '^shell_harness_' --output-on-failure
```

Build all targets before running the entire CTest collection.
`atlas_native_tests` builds the harness and the independent [Notes](notes.md) and [Messages](messages.md) tests. `BUILD_TESTING=OFF` still builds the runnable harness and
component checks, without downloading the baseline LittleFS fixture dependency.

Each script command produces a JSON line with deterministic observations. The
first line labels synthetic memory storage, no devices and logical frame
snapshots. The final line contains `result: pass` and the assertion count.
Observations use sorted names and string values, including numeric counters.
There are no wall-clock timestamps, addresses, filenames or real user records
in the trace. Errors identify the script line on stderr and exit 1; command-line
usage errors exit 2. At least one successful `expect` is required for exit 0.

## Scenarios

The checked-in [scripts](../tools/native/headless/scenarios) use synthetic data:

| Scenario | Verified behavior |
| --- | --- |
| `routes.atlas` | Seven Home routes, Extras → Dice, Settings subpages and diagnostic navigation, Back, non-hit coordinates, unavailable/error startup. |
| `contacts.atlas` | Real form validation, draft retention on write failure, successful codec/blob save, reload after simulated boot, read/corruption errors, frozen frame feedback. |
| `input.atlas` | Key down/up, touch coalescing, deadline expiry, saturation, bounded drain, held-state resync. |
| `completion.atlas` | Compose intent, unavailable fixture completion, in-flight Back guard, stale/duplicate generation rejection after close/reopen. |
| `frames.atlas` | Snapshot/coalescing, terminal request lock, result/ID/deadline rules, 32-bit frame-time wrap with 64-bit uptime. |
| `clock.atlas` | Manual date and time form, minute and leap-day rollover, reset on simulated boot. |

The replay verifier runs every scenario three times, compares full trace bytes
and parses JSON. The six scenarios contain 153 expected-value assertions per
pass. It also verifies missing-file/usage, wrong expectations, unknown commands
and fields, invalid numeric input, extra arguments, missing boot and scripts
without assertions fail correctly. Run it independently:

```bash
python3 -B tools/native/headless/verify_replay.py \
  build/native/atlas_shell_harness tools/native/headless/scenarios
```

## Script commands

Scripts are trusted local test inputs. Blank lines and full-line `#` comments
are ignored. Start with `boot`. Strings after `text` or `expect FIELD` consume
the rest of the line; an empty expected string is permitted. No quoted-string
or inline-comment syntax is supported. Text is printable ASCII.

| Command | Meaning |
| --- | --- |
| `boot unavailable` / `boot error` | Reset shell, clock, input and frame queue, then load synthetic contacts. Error uses an explicitly failing fixture probe. Blobs and injected storage faults survive this simulated boot within one process. |
| `press KEY` | Enqueue down/up, then drain. `UP`/`DOWN` normalize to the existing W/S navigation values; `ENTER`, `BACK`, `SPACE` or one printable character are supported. |
| `text TEXT` | Deliver each printable character as a down/up pair, with a drain between characters. |
| `tap X Y` | Enqueue logical pointer down/up and drain. Coordinates are in the existing 240x320 shell space, not a physical screen transform. |
| `key CODE KEY DOWN` | Queue a normalized key event; code 0–255, down 0/1. No drain. |
| `touch X Y DOWN` | Queue a normalized logical pointer event; signed 16-bit coordinates and down 0/1. No drain. |
| `drain` | Call the real dispatcher with its eight-event bound and real shell consumers; consume resync flags and clear held-state fields. |
| `advance MS` | Advance fixture monotonic uptime without sleeping; overflow is rejected. |
| `storage ok` / `write-error` / `read-error` / `corrupt` | Control the private synthetic legacy blob provider; corrupt writes a deliberately invalid contact blob. |
| `service contacts` / `reload` / `time` / `status` | Explicitly call existing contact-action/load, manual-time or status functions. No background service loop. |
| `compose begin` | Bind a pending intent to the current app generation; mark only the fixture request in flight. |
| `compose result GENERATION` | Evaluate the real completion predicate against a disposable candidate carrying the injected generation. If accepted, apply synthetic **unavailable** feedback; no success/send or real modem operation. |
| `frame submit full` / `partial` / `sleep` | Submit a real logical `RenderQueue` snapshot. Sleep sets only the request's simulated terminal intent. |
| `frame take` | Capture the queued snapshot as the fixture's active observation. |
| `frame finish RESULT EXPECTED_ID` | Evaluate the existing terminal-success predicate with `complete`, `busy-timeout`, `busy-missing` or `deadline`. Repeated calls test candidate results; this does not emulate a physical worker lifecycle. |
| `expect FIELD VALUE` | Compare the current observation exactly; mismatch fails with line, field, expected and actual value. |

The executable's [observation map](../tools/native/headless/main.cpp) is the
field inventory. Names include `page`, `selection`, `generation`, `now_ms`,
`status.first`, `contact.feedback`, `queue.expired`, `resync`, `frame.page` and
`frame.terminal_ok`. Input shortcuts require an empty queue. Use explicit queued
events plus `drain` for saturation/deadline tests.

## Ownership and evidence limits

The [CMake target](../cmake/ShellHarness.cmake) links the 003-04 component
libraries `atlas_shell` and `atlas_input`. Its explicitly linked `atlas_blob_fixture`
[blob provider](../tools/native/headless/fixture_storage.cpp) supplies the existing
legacy `storage::read/write/capacity` contract in memory. It is not a production
Linux persistence adapter. No fake SDK include is added. All former platform
storage include allowances are removed; 16 contract pins use revision
003-09-r1. Baseline codec sources are explicitly split; sanitizer modes remain fixed. Harness/component builds use standard C++11
with strict warnings; these new fixture runs do not claim sanitizer coverage of
the separately compiled component libraries.

Frame observations inspect the actual captured shell model and copied feedback,
not rendered pixels. Scenario control chooses when services and completions run;
there is no parallel copy of the board's runtime scheduler. Moving this fixture
onto the extracted shared start/tick path is future work. No capability report
is evidence of real cellular, sleep, keyboard hardware or display behavior.
Linux ARM64 Docker VM execution is not physical Pi or x86-64 hardware proof.
