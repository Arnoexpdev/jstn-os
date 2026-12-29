"""Synthetic area and cross-process checks. No downloads, card or GPS required."""

from pathlib import Path
import os
import subprocess
import sys
import tempfile
import build

box = (77590000, 12970000, 77600000, 12980000)
a = (1, (77591000, 12971000))
b = (2, (77592000, 12971000))
c = (3, (77593000, 12971000))
d = (4, (77592000, 12972000))
e = (5, (77593000, 12972000))
f = (6, (77594000, 12971000))
g = (7, (77595000, 12971000))
tags = {"highway": "residential"}
assert build.directions(tags) == (1, -1)
assert build.directions(dict(tags, oneway="-1")) == (-1,)
for extra in (
    {"access": "private"},
    {"motorcycle": "no"},
    {"area": "yes"},
    {"highway": "footway"},
    {"highway": "steps"},
    {"access:conditional": "no @ (Su)"},
):
    assert not build.directions({**tags, **extra})
ways = [
    (11, [a, b], (1,), 1),
    (12, [b, c], (1,), 0),
    (13, [b, d, e, c], (1,), 0),
    (14, [f, g], (1, -1), 0),
]
turns = [("no_straight_on", [("from", "w", 11), ("via", "n", 2), ("to", "w", 12)])]
places = set()
for i in range(85):
    build.add_name(places, {"name": f"Market {i:02}", "shop": "bakery"}, c[1], box)


with tempfile.TemporaryDirectory() as td:
    # macOS /var is a symlink. Keep the real provider’s no-symlink rule.
    root = Path(td).resolve(strict=True)
    area = root / "BLR.MAP"
    for sub in ("blobs", "records"):
        (root / sub).mkdir(mode=0o700)

    def run(*commands, gps="", status=None):
        env = dict(os.environ, ATLAS_MAP=str(area), ATLAS_SIM_GPS=gps)
        if status:
            commands += ("map-check " + status,)
        subprocess.run(
            [sys.argv[2], root / "blobs", root / "records"],
            env=env,
            input="\n".join(commands) + "\n",
            text=True,
            timeout=12,
            check=True,
        )

    # A gate near C should beat a disconnected road next to the interior pin.
    park = [
        (8, (77593100, 12971050)),
        (9, (77594900, 12971050)),
        (10, (77594900, 12972400)),
        (11, (77593100, 12972400)),
        (8, (77593100, 12971050)),
    ]
    data = build.pack(box, 20261223, ways, set(), turns, places, parks=[park], gates={8})
    # Removing a barrier must be an explicit source change.
    blocked = build.graph(ways, {2}, turns, box, {})[1]
    assert not blocked.get(1)
    # A failed readback must leave the previous generation intact.
    from unittest.mock import patch

    area.write_bytes(b"old")
    with patch.object(build.os, "replace", side_effect=OSError("interrupted")):
        try:
            build.publish(data, area)
        except OSError:
            pass
        else:
            raise AssertionError("Expected interrupted publication")
    assert area.read_bytes() == b"old"
    build.publish(data, area)
    subprocess.run([sys.argv[1], area], check=True, timeout=12)
    enter = "key enter"
    home = "tap 30 300"
    saved = (home, enter, enter)
    pins = root / "blobs" / "map_pins_v1.blob"
    # Select a search result, then navigate without creating a pin.
    mark = (home, enter, "key s", enter, "key m", "key a", "key r", enter, "tap 20 120")
    run(*mark, "tap 202 281", gps="12.971,77.591", status="route")
    run(*mark, "key n", status="waiting")
    run(*mark, "tap 130 164", "key n", "tap 172 281", "key n", gps="12.971,77.591", status="route")
    assert not pins.exists()
    run(
        home,
        "key s",
        enter,
        "key g",
        "key a",
        "key t",
        "key e",
        enter,
        gps="12.971,77.593",
        status="saved",
    )
    before = pins.read_bytes()
    assert len(before) == 812 and b"gate\x00" in before
    run(*mark, "key n", gps="12.971,77.591", status="route")
    assert pins.read_bytes() == before
    run(*saved, "key f", "key G", enter, enter, gps="12.971,77.591", status="route")
    run(*saved, enter, status="waiting")
    area.unlink()
    run(*saved, enter, gps="12.971,77.591", status="missing")
    assert pins.read_bytes() == before
    run(*saved, "key r", "key 2", enter, status="saved")
    assert b"gate2\x00" in pins.read_bytes() and before[8:20] == pins.read_bytes()[8:20]
    build.publish(data, area)
    run(*saved, enter, gps="12.971,77.591", status="route")
    with area.open("r+b") as out:
        out.write(b"bad")
    run(*saved, enter, gps="12.971,77.591", status="damaged")
    run(*saved, "key d", enter, status="empty")

    build.publish(data, area)
    # Search the area, tap a result and adjust its location before naming it.
    run(
        *mark,
        "tap 130 164",
        "tap 140 281",
        "key x",
        enter,
        status="saved",
    )
    import struct

    x, y, slot = struct.unpack_from("<iiI", pins.read_bytes(), 8)
    assert (x, y, slot) == (77593185, 12971000, 2)
    run(*saved, enter, gps="12.971,77.591", status="route")
