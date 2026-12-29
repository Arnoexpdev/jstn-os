#!/bin/bash
# The caller supplies a private directory with base.img and atlas_desktop.
# No disk arguments or media writing. Existing output directories are refused.
set -eu
umask 077
test "$#" = 1 && test -d "$1" || exit 2
work=$(cd "$1" && pwd -P)
product=$(cd "$(dirname "$0")" && pwd -P)
for input in base.img atlas_desktop; do
    test -f "$work/$input" && test ! -L "$work/$input" || exit 2
done
builder=jstn-os-pi-tools:003-32
id=$(docker image inspect --format '{{.Id}}' "$builder")
test "$id" = sha256:75402b733bdaf569186ea6139beab21d714747db52a7f3705e5384d40aa05b5d
test ! -e "$work/A" && test ! -e "$work/B" || exit 2
for name in A B; do
    out="$work/$name"
    mkdir -m 700 "$out"
    docker run --rm --pull=never --network none --platform linux/arm64 \
      --user "$(id -u):$(id -g)" --cap-drop ALL --security-opt no-new-privileges \
      --read-only -v "$product:/product:ro" -v "$work/atlas_desktop:/input/atlas_desktop:ro" \
      -v "$work/base.img:/input/base.img:ro" -v "$out:/out" -w /out \
      "$id" python3 -B /product/image.py >"$out/build.log" 2>&1 || {
        tail -20 "$out/build.log" >&2
        exit 1
    }
    tail -1 "$out/build.log"
done
cmp "$work/A/build/manifest.json" "$work/B/build/manifest.json"
cmp "$work/A/build/jstn-os.img" "$work/B/build/jstn-os.img"
echo 'Both manifests and images are byte-identical.'
