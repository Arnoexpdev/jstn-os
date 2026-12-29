#!/usr/bin/env python3
"""Build a read-only AtlasOS area from a local OSM extract. No network access."""

import argparse
from collections import Counter, defaultdict
import datetime
from pathlib import Path
import math
import os
import struct
import tempfile
import zlib

CELL = 5000  # microdegrees
BLOCK = 4092
DEFAULT = (77350000, 12750000, 77850000, 13250000)
ROADS = set(
    "motorway trunk primary secondary tertiary unclassified residential living_street service road".split()
)
MAJOR = set("motorway trunk primary secondary tertiary".split())
ALLOWED = {"yes", "permissive", "designated"}
CATEGORIES = (
    "place",
    "amenity",
    "railway",
    "tourism",
    "leisure",
    "shop",
    "office",
    "healthcare",
    "public_transport",
    "aeroway",
    "building",
    "highway",
)
PROFILES = ("access", "vehicle", "motor_vehicle", "motorcar", "motorcycle")


def ascii_text(s, limit):
    return " ".join(s.encode("ascii", "ignore").decode().split())[:limit].strip()


def directions(tags):
    """Conservative common road policy. Never promote an unknown class to a shortcut."""
    kind = tags.get("highway", "")
    if (
        kind.removesuffix("_link") not in ROADS
        or tags.get("area") == "yes"
        or tags.get("service") in ("driveway", "parking_aisle", "emergency_access")
        or "construction" in tags
        or "proposed" in tags
    ):
        return ()
    for key in PROFILES:
        if tags.get(key, "yes") not in ALLOWED or key + ":conditional" in tags:
            return ()
    if any(k.startswith("oneway:") and not k.startswith("oneway:bicycle") for k in tags):
        return ()
    default = (
        "yes" if kind == "motorway" or tags.get("junction") in ("roundabout", "circular") else "no"
    )
    result = []
    for sense, label, options in [
        (1, "forward", ("yes", "true", "1")),
        (-1, "backward", ("-1", "reverse")),
    ]:
        if tags.get("oneway", default) in options + ("no", "false", "0") and all(
            tags.get(k + ":" + label, "yes") in ALLOWED for k in PROFILES
        ):
            result.append(sense)
    return tuple(result)


def cell(p, box):
    x, y = p
    west, south, east, north = box
    if west <= x < east and south <= y < north:
        return (y - south) // CELL * ((east - west) // CELL) + (x - west) // CELL
    return -1


def add_name(names, tags, p, box):
    if cell(p, box) < 0:
        return
    kind = next((tags[k] for k in CATEGORIES if k in tags), "")
    if not kind:
        return
    label = ascii_text(kind.replace("_", " "), 14)
    primary = None
    for field in ("name:en", "name", "alt_name", "short_name"):
        for candidate in tags.get(field, "").split(";"):
            name = ascii_text(candidate, 39)
            if len(name) >= 2 and any(c.isalpha() for c in name):
                entry = (name.lower(), name, label, p)
                names.add(entry)
                primary = primary or entry
    return primary


def read_source(path, box):
    import osmium

    names, ways, barriers, turns = set(), [], set(), []

    context, parks, gates, labels = [], [], set(), {}

    class Reader(osmium.SimpleHandler):
        def node(self, n):
            if not len(n.tags):
                return
            t = dict(n.tags)
            if t.get("barrier", "no") != "no" or any(
                t.get(k, "yes") not in ALLOWED for k in PROFILES
            ):
                barriers.add(n.id)
            if (
                t.get("entrance") in ("yes", "main") or t.get("barrier") in ("gate", "lift_gate")
            ) and (t.get("access", "yes") in ALLOWED and t.get("locked") != "yes"):
                gates.add(n.id)
            if "name" in t or "name:en" in t:
                add_name(names, t, position(n), box)

        def way(self, w):
            t = dict(w.tags)
            if len(w.nodes) < 2 or not all(n.location.valid() for n in w.nodes):
                return
            if "name" in t or "name:en" in t:
                # A mapped point on the outline, never claimed to be an entrance.
                labels[w.id] = add_name(names, t, position(w.nodes[len(w.nodes) // 2]), box)
            dirs = directions(t)
            if dirs:
                ways.append(
                    (
                        w.id,
                        [(n.ref, position(n)) for n in w.nodes],
                        dirs,
                        int(t["highway"].removesuffix("_link") in MAJOR),
                    )
                )

            elif t.get("leisure") in ("park", "garden") or t.get("natural") == "water":
                outline = [(n.ref, position(n)) for n in w.nodes]
                context.append((w.id, [p for _, p in outline], 3))
                if t.get("leisure") == "park" and w.is_closed():
                    parks.append(outline)
            elif t.get("highway") in (
                "footway",
                "pedestrian",
                "path",
                "steps",
                "cycleway",
                "track",
            ):
                context.append((w.id, [position(n) for n in w.nodes], 2))
            elif t.get("railway") in ("rail", "subway", "light_rail") and t.get("tunnel") != "yes":
                context.append((w.id, [position(n) for n in w.nodes], 4))

        def relation(self, rel):
            if not rel.tags.get("type", "").startswith("restriction"):
                return
            tags = dict(rel.tags)
            for key in (
                "restriction",
                "restriction:motor_vehicle",
                "restriction:motorcar",
                "restriction:motorcycle",
                "restriction:conditional",
                "restriction:motor_vehicle:conditional",
            ):
                if key in tags:
                    turns.append(
                        (
                            tags[key].split("@")[0].strip(),
                            [(m.role, m.type, m.ref) for m in rel.members],
                        )
                    )

    def position(n):
        return round(n.location.lon * 1e6), round(n.location.lat * 1e6)

    Reader().apply_file(str(path), locations=True)
    return ways, barriers, turns, names, context, labels, parks, gates


def add_strokes(lines, box, start, p, style):
    if cell(start, box) < 0 or cell(p, box) < 0:
        return
    dx, dy = p[0] - start[0], p[1] - start[1]
    parts = max(1, math.ceil(max(abs(dx), abs(dy)) / 400))
    for j in range(parts):
        u = (start[0] + dx * j // parts, start[1] + dy * j // parts)
        v = (start[0] + dx * (j + 1) // parts, start[1] + dy * (j + 1) // parts)
        for tile in sorted({cell(q, box) for q in (u, v, (u[0], v[1]), (v[0], u[1]))}):
            lines[tile].append((*u, *v, style))


def graph(ways, barriers, turns, box, keys):
    """Keep junctions, turns and bends. Short straight runs share an edge."""
    uses = Counter(n for _, line, _, _ in ways for n, _ in line)
    roads = {oid: i + 1 for i, (oid, *_) in enumerate(ways)}
    controls = defaultdict(list)
    blocked = set()
    for rule, members in turns:
        via = [n for role, kind, n in members if role == "via" and kind == "n"]
        sources = [
            roads[n] for role, kind, n in members if role == "from" and kind == "w" and n in roads
        ]
        ends = [roads.get(n, 0) for role, kind, n in members if role == "to" and kind == "w"]
        if len(via) != 1 or any(role == "via" and kind == "w" for role, kind, _ in members):
            # Do not silently allow a prohibited via-way manoeuvre.
            blocked.update(sources)
            continue
        for src in sources:
            for end in ends or [0]:
                controls[via[0]].append((src, end, int(rule.startswith("only_"))))
    locations, outgoing, lines = {}, defaultdict(list), defaultdict(list)
    for oid, points, dirs, major in ways:
        road = roads[oid]
        if road in blocked:
            continue
        prev = None
        for i, (node, p) in enumerate(points):
            if node in barriers or cell(p, box) < 0:
                prev = None
                continue
            if prev:
                a, start = prev
                dx, dy = p[0] - start[0], p[1] - start[1]
                if (
                    i + 1 < len(points)
                    and uses[node] == 1
                    and node not in controls
                    and points[i + 1][0] not in barriers
                    and cell(points[i + 1][1], box) >= 0
                ):
                    nx, ny = points[i + 1][1]
                    vx, vy = nx - start[0], ny - start[1]
                    length = math.hypot(vx, vy)
                    if 0 < length < 380 and abs(dx * vy - dy * vx) < 12 * length:
                        continue
                if a != node:
                    locations[a], locations[node] = start, p
                    add_strokes(lines, box, start, p, major | (keys.get(oid, 0) << 8))
                    cost = max(1, math.ceil(math.hypot(dx * 0.108, dy * 0.111)))
                    if 1 in dirs:
                        outgoing[a].append((node, road, cost))
                    if -1 in dirs:
                        outgoing[node].append((a, road, cost))
            prev = node, p
    return locations, outgoing, controls, lines


def pack(box, date, ways, barriers, turns, names, context=(), labels=None, parks=(), gates=()):
    west, south, east, north = box
    cols, rows = (east - west) // CELL, (north - south) // CELL
    if not (
        0 < cols <= 200
        and 0 < rows <= 200
        and west + cols * CELL == east
        and south + rows * CELL == north
        and 70000000 <= west < east <= 85000000
        and 11500000 <= south < north <= 14500000
    ):
        raise ValueError("Select a rectangle near Bengaluru in multiples of 0.005 degrees")
    names = sorted(names)
    name_ids = {entry: i + 1 for i, entry in enumerate(names)}
    keys = {oid: name_ids[key] for oid, key in (labels or {}).items() if key}
    positions, outgoing, controls, lines = graph(ways, barriers, turns, box, keys)
    for oid, points, kind in context:
        for u, v in zip(points, points[1:]):
            add_strokes(lines, box, u, v, kind | (keys.get(oid, 0) << 8))
    # Index closed park polygons by cell so an interior pin can use a mapped gate.
    polygons = defaultdict(list)
    for park in parks:
        if not any(n in gates for n, _ in park) or any(cell(p, box) < 0 for _, p in park):
            continue
        tiles = [cell(p, box) for _, p in park]
        xs = [t % cols for t in tiles]
        for y in range(min(tiles) // cols, max(tiles) // cols + 1):
            for x in range(min(xs), max(xs) + 1):
                polygons[y * cols + x].append(park)
    vertices = bytearray()
    if not positions:
        raise ValueError("No usable roads")
    grouped = defaultdict(list)
    ids = {}
    for n in positions:
        grouped[cell(positions[n], box)].append(n)
    for i in range(rows * cols):
        for n in grouped[i]:
            ids[n] = len(ids)
    cells, nodes, edges, rules, strokes, places = (bytearray() for _ in range(6))
    for i in range(rows * cols):
        cells.extend(struct.pack("<III", len(nodes) // 20, len(strokes) // 20, len(vertices) // 12))
        for polygon in polygons[i]:
            for j, (node, pt) in enumerate(polygon):
                flags = int(node in gates) | (2 if j == len(polygon) - 1 else 0)
                vertices.extend(struct.pack("<iiI", *pt, flags))
        for n in grouped[i]:
            arcs = outgoing.get(n, ())
            limits = controls.get(n, ())
            nodes.extend(
                struct.pack(
                    "<iiIIHH",
                    *positions[n],
                    len(edges) // 12,
                    len(rules) // 12,
                    len(arcs),
                    len(limits)
                )
            )
            for target, road, cost in arcs:
                edges.extend(struct.pack("<III", ids[target], road, cost))
            for rule in limits:
                rules.extend(struct.pack("<III", *rule))
        for line in lines[i]:
            strokes.extend(struct.pack("<iiiiI", *line))
    cells.extend(struct.pack("<III", len(ids), len(strokes) // 20, len(vertices) // 12))
    for _, name, kind, p in names:
        places.extend(struct.pack("<ii40s16s", *p, name.encode("ascii"), kind.encode("ascii")))
    header = struct.pack(
        "<8sIiiii8I",
        b"ATLMAP02",
        date,
        *box,
        cols,
        rows,
        len(ids),
        len(edges) // 12,
        len(rules) // 12,
        len(strokes) // 20,
        len(names),
        len(vertices) // 12
    )
    return b"".join((header, cells, nodes, edges, rules, strokes, places, vertices))


def publish(data, path):
    """Check bytes on disk before replacing the previous file."""
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as f:
        stage = Path(f.name)
        try:
            for i in range(0, len(data), BLOCK):
                page = data[i : i + BLOCK].ljust(BLOCK, b"\0")
                f.write(page + struct.pack("<I", zlib.crc32(page)))
            f.flush()
            os.fsync(f.fileno())
            f.close()
            with stage.open("rb") as check:
                for i in range(0, len(data), BLOCK):
                    page = check.read(4096)
                    if page[:BLOCK] != data[i : i + BLOCK].ljust(BLOCK, b"\0") or page[
                        BLOCK:
                    ] != struct.pack("<I", zlib.crc32(page[:BLOCK])):
                        raise ValueError("Package readback failed")
            os.replace(stage, path)
        finally:
            stage.unlink(missing_ok=True)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("source", type=Path)
    p.add_argument("output", type=Path)
    p.add_argument("--date", required=True, type=datetime.date.fromisoformat)
    p.add_argument("--bbox", nargs=4, type=float, metavar=("WEST", "SOUTH", "EAST", "NORTH"))
    args = p.parse_args()
    if args.source.resolve() == args.output.resolve():
        p.error("Use a separate output file")
    box = tuple(round(n * 1e6) for n in args.bbox) if args.bbox else DEFAULT
    data = pack(box, int(args.date.strftime("%Y%m%d")), *read_source(args.source, box))
    publish(data, args.output)
    print("Nodes, edges, rules, map segments, names:", struct.unpack_from("<5I", data, 36))
    print("Package bytes:", args.output.stat().st_size)


if __name__ == "__main__":
    main()
