# Jstn OS for Raspberry Pi 3 Model B+

The [distribution review](../../THIRD_PARTY_NOTICES.md#raspberry-pi-images)
describes the notices and source required for an image. The build scripts
do not prepare a complete redistributable license and source bundle.

This 003-32/33 development image uses Raspberry Pi OS Lite Bookworm ARM64
and the [common Linux executable](../../docs/desktop-preview.md).
Direct SDL KMSDRM requires an HDMI display, the DRM master seat,
the Pi VC4 driver and USB input. The sysroot enumerated KMSDRM. The ARM64
container lacks physical devices. Test boot and input separately on the Pi.

## Build from the pinned inputs

Use a private empty build directory with at least 25 GiB free, a non-root
account and ARM64 Docker execution. This experimental target is supplied
as source and pinned manifests. The original builder image and executable
are not distributed. The following commands require matching local inputs.

Start with the [ARM64 cross build](../../docs/arm64-build.md), the
[builder Dockerfile](Dockerfile), the [package list](builder-packages.lock)
and the [input hashes](inputs.json). The [build script](build-pair.sh) checks
the builder image and the [runtime lock](runtime.lock.json) pins the M8
binary. The Jstn OS window title changes the executable. A fresh build
requires a separate review of the new ARM64 executable and its hash
before it can pass that lock. The service names, accounts and data paths
remain stable across the rename.

The expected local image tags are `jstn-os-sysroot:003-31` for the
ARM64 base and `jstn-os-pi-tools:003-32` for the builder. Reuse matching
local images by tagging them with these names. The build script still
checks the builder's original image ID.

The [official base directory](https://downloads.raspberrypi.com/raspios_oldstable_lite_arm64/images/raspios_oldstable_lite_arm64-2026-12-20/)
provides the exact release and checksum. From the repository root, with
WORK pointing at the private build directory and M8 at the ARM64 build root, run

```sh
base=https://downloads.raspberrypi.com/raspios_oldstable_lite_arm64/images/raspios_oldstable_lite_arm64-2026-12-20/2026-12-20-raspios-bookworm-arm64-lite.img.xz
curl --fail --location "$base" --output "$WORK/base.xz"
(cd "$WORK" && echo '907c35ced8421142d0520cfb590b3856554b909a97260d75f0420f869ea3cc46  base.xz' | shasum -a 256 -c - && xz -dkc base.xz >base.img)
cp "$M8/arm/tools/native/desktop/atlas_desktop" "$WORK/atlas_desktop"
bash products/pi3b-plus/build-pair.sh "$WORK"
```

Two clean, unprivileged, offline containers read the same immutable inputs
and produce A/build/jstn-os.img and B/build/jstn-os.img under WORK. Each has a
manifest.json recording sizes, table, raw, partition, kernel, DTB, overlay
and file hashes. The wrapper refuses existing output directories. Use a
fresh directory after any failed run. Compare both full images and both
manifests. No disk devices, mounts or host package installation are used.

The [builder](image.py) copies the vendor boot region unchanged and edits
a regular ext4 file with debugfs. It checks e2fsck, reads back each file,
checks symlink destinations and verifies the root copy. The private
[library bundle](bundle.py) includes VC4, EGL, GBM and SDL, sharing the
base loader, libc and libudev. No package manager runs on first boot.
Review redistribution and dependency updates before distributing any image.

## Boot and recovery

Preserve a separate known-good card. Only use explicitly identified
disposable media after owner approval and backup. Verify the image-length
readback before ejecting. Power off before swapping cards. Connect HDMI
and USB keyboard/mouse before powering up. The vendor firstboot script
may reboot once. No desktop, password setup, SSH or automatic EEPROM
update is required. The stock pi and root accounts are locked.

The [service](atlas.service) uses an unprivileged sysusers account with
local input, tty and graphics groups. It starts from multi-user.target,
uses tty1, and creates private 0700 storage at /var/lib/atlas/blobs and
/var/lib/atlas/records. The default power actions remain unavailable.
F12 exits the app. Systemd requests restart after five seconds and limits
startup to five attempts per 90 seconds. Repeated failures require a
restart after resolving the cause. Check that a synthetic contact survives a restart.

The read-only [diagnostic console](console.sh) is configured on tty2.
Ctrl+Alt+F2 may leave Jstn OS visible. Console switching needs hardware verification.
Ctrl+Alt+F1 is the intended return shortcut. Volatile journal
storage is limited to 16 MiB. Ctrl+Alt+Delete **once** requests system poweroff
through the systemd target when the console receives it. Confirm shutdown
before removing power. These physical shortcuts still need Pi verification.

For missing HDMI, input or storage failures, preserve observations, stop
testing and use the spare card for recovery. Do not reformat a failed data
card. Keep synthetic test data separate. Do not install this image on a
T-Deck. No real modem, battery, Wi-Fi or Bluetooth control is exposed.
