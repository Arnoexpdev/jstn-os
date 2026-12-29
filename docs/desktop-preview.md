# Linux desktop preview

The optional SDL2 preview runs the shared Jstn OS startup, tick, input dispatcher
and painter. It uses a monotonic clock and private Linux storage. Modem, voice,
Wi-Fi, Bluetooth, battery readings and power operations are unavailable. The
[status bar](../firmware/README.md#status-bar) shows a dash for cellular,
question marks on the radios and an unknown battery level. Use synthetic data only.

## Build and launch on Linux

Install CMake, Ninja, a C++11 compiler and SDL2 development files (tested
with Debian 12 libsdl2-dev 2.26.5+dfsg-1). Build from the repository root.

```sh
cmake -S . -B build/desktop -G Ninja -DATLAS_DESKTOP=ON -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Debug
cmake --build build/desktop --target atlas_desktop
root=$(mktemp -d)
mkdir -m 700 "$root/blobs" "$root/records"
build/desktop/tools/native/desktop/atlas_desktop "$root/blobs" "$root/records" 240 320
```

Keep both paths to reopen the same data. The optional last two numbers are
logical width and height (1–4096, requiring a nonempty fitted reference).
Try 480 640 and resize the window. Statistics reports drawable pixels.
The pointer transform accounts for window scaling and both sets of bars.

Use Up/Down or w/s, Enter, Backspace/Escape, printable ASCII or the primary
mouse button. F12 or window close exits. Text input is delivered as paired
press/release events. Losing focus releases a held pointer and cancels
a pending Home tap. Press Up from Messages, then Enter twice for
[Extras → Dice](version-4-ad-hoc-mobile-improvements/home.md#extras).
Click the die or press Enter to roll. Set
`ATLAS_PREVIEW_TRACE=1` for page, selection, contact count and frame results.
An SDL update failure terminates with nonzero status. A completed frame means
SDL accepted the surface update.

In [Messages](messages.md), N starts a number, R replies and Escape backs out
of a draft. The preview can open the editor without modem access. A new
private directory begins with an empty inbox.

In [Notes](../firmware/README.md#notes), use Left and Right to move within a
field, Shift+Enter for a new body line and Escape to go back. Enter advances
from title to body to Save. Saved notes use the same private blob directory
on restart. F12 and window close exit immediately, so save first.

For [Bengaluru Maps](offline-maps.md#try-the-linux-preview), set `ATLAS_MAP`
to the absolute path of a local `BLR.MAP` and `ATLAS_SIM_GPS` to a test
latitude,longitude before launch. Pin storage uses the private blob directory.
Omit either variable to test a missing map or GPS fix.

## Automated checks

The [Dockerfile](../tools/native/desktop/Dockerfile) builds the amd64 test
environment using Debian packages. Build with the desktop directory as the
context. The image contains tooling only. Package repositories can change.

```sh
docker build --platform linux/amd64 -t jstn-os-preview:003-21 tools/native/desktop
```

Inside that environment mount the repository read-only at /src, a writable
build location at /work and the approved LittleFS 2.9.3 source at /deps.
Run as a non-root user with a writable home and networking disabled.

```sh
cd /work
export SDL_VIDEODRIVER=x11 SDL_RENDER_DRIVER=software LIBGL_ALWAYS_SOFTWARE=1
cmake -S /src -B build -G Ninja -DATLAS_DESKTOP=ON -DATLAS_LITTLEFS_SOURCE_DIR=/deps -DATLAS_ENABLE_SANITIZERS=OFF
cmake --build build -j6
ctest --test-dir build -j4 --output-on-failure --timeout 120
```

The window test compares a complete synthetic Home surface to the reviewed reference. The route
test captures visible X11 windows, comparing the Home body separately because
the clock and status icons can vary. It visits all apps and the six Settings pages, exercises Notes, saves a synthetic contact,
compares its editor with manual number entry, restarts, resizes, checks bar rejection and switches focus during a click.
See `build/tools/native/desktop` for images and traces. Emulated amd64 runs
do not establish native x86 hardware or physical Pi behavior.

### Emulated amd64 with sanitizers

If Mesa's LLVM JIT crashes in AddressSanitizer during Xvfb presentation,
the M7 verification used the following software path with sanitizers enabled.

```sh
GALLIUM_DRIVER=softpipe SDL_FRAMEBUFFER_ACCELERATION=0 \
  ctest --test-dir build -R 'desktop_routes|window_pixels' --output-on-failure
```
