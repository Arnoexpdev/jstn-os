# Offline Maps for Bengaluru

Maps is an experimental offline navigator for Bengaluru. The Linux preview
uses simulated GPS. The T-Deck Pro uses a local map file and a GPS fix.
See the [engine design](offline-maps-design.md) for the data format and limits.

## Navigate without saving

1. Open **Maps → Search → Search map**. Type `spice garden`, press Enter and
   select a result. You can also start from **Browse / drop pin**.
2. Check the centre marker. Tap the map or use **W/A/S/D** to adjust it.
   Choose **Navigate** beside **Pin**, or press **N**. Leave the marker at the
   destination. The **GPS** button moves the marker back to your location.
3. Maps calculates a road route from the latest fresh GPS fix. If you see
   **Waiting for GPS**, keep Maps open. The route starts automatically once
   a fix arrives. **Stop** or Back returns to the marked spot at the same zoom.

This trip is temporary and leaves Saved Places unchanged. To keep the point,
choose **Pin** or press Enter on the map instead.

## Save a place and return to it

1. Open **Maps**. At a gate or meeting point, wait for **GPS FIX**. Choose
   **Save my location**, check the coordinates, type a name like `Meet here`
   and select **Save**. The position freezes when you open the editor.
   Neither a map listing nor an SD card is needed for this step.
2. Later open **Maps → Search → Saved Places**. Tap the filter or press **F**,
   type `mee`, then press Enter. Matching ignores case. Two spots can have the
   same name, so compare the coordinates under each one.
3. Tap the place or press Enter on the selected row. Maps starts the road
   calculation from the current fix. It waits if GPS is stale. There is one
   road profile and no travel-mode menu.
4. The thick line shows the road route. The circle marks the position used
   for the calculation. Read the remaining road distance and the next bend or
   end distance below the map. **Pin gap** is the straight-line distance from
   the road endpoint to your actual pin. A park may have a separate approach
   via a mapped gate. Reaching the road endpoint does not establish arrival
   at the pin. **Stop** or Back returns to your list.

This is early guidance. Bends can differ from junction instructions. A map
can miss a road closure, gate or access rule. Check signs and the actual
approach before relying on it. No live traffic or walking guidance is included.

## Drop a pin without being there

Choose **Browse / drop pin**. Tap a spot to centre it or use **W/A/S/D**.
Zoom with **I** and **O** or the plus and minus buttons. **G** centres on a
fresh GPS fix and **B** returns to central Bengaluru. The view is north-up.
The footer shows the map date as YYYYMMDD and scale in metres per pixel.
Saved pins appear as little markers. Press Enter or tap **Pin**, check the
coordinates and give the spot a name. Cancel to reposition it.

**Search → Search map** finds named features and aliases in the installed
area. Type the beginning of a name such as `cubbon park`, then press Enter.
Compare category and location. The park and metro station have separate hits
and a stop can have multiple entries. Choose a result to centre the map,
adjust it to the correct gate, then choose **Navigate** or **Pin**.
This search covers indexed names.
There is no full address search or Kannada text entry yet.

**W/S** moves through lists, including across pages of four. On a selected
saved place, **R** renames and **D** asks before deleting. Use Backspace to
erase text and Back to cancel. The limit is 20 saved places of up to 27
printable ASCII characters each. A failed write keeps the draft for retry.

## What stays available

| Situation | What to expect |
| --- | --- |
| No internet or NAS | The phone uses internal pins, local satellite positioning and the installed area. |
| Card missing or map damaged | Saved Places still shows names and coordinates. Restore a verified package, then retry the map action. |
| No fix | Browse the card, drop a pin or select a destination and wait. Cancel at any time. |
| Outside the area, no nearby road, disconnected graph or search too large | The screen explains the failure. There is no substitute route across a gap. |
| Incoming call | Call controls take priority. The selected destination stays in memory. Physical timing is unverified. |
| Map replacement | Pins stay in phone storage at their original coordinates. An SD card copy alone will not back them up. |

## Try the Linux preview

Follow the [desktop setup](desktop-preview.md) for SDL2, CMake and the
compiler. From the repository root, with a package at the indicated path,
run the following in one shell. The public example location is simulated.
Keep the same two directories when restarting to check persistence.

```sh
cmake -S . -B build/desktop -DATLAS_DESKTOP=ON -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Debug
cmake --build build/desktop --target atlas_desktop
root=$(mktemp -d)
mkdir -m 700 "$root/blobs" "$root/records"
export ATLAS_MAP="$HOME/maps/BLR.MAP"
export ATLAS_SIM_GPS=12.977627,77.591005
build/desktop/tools/native/desktop/atlas_desktop "$root/blobs" "$root/records"
```

Press Up once on Home, then Enter. **SIM GPS** identifies the fixed
latitude,longitude input. Unset `ATLAS_SIM_GPS` to try a missing fix or
`ATLAS_MAP` to simulate a missing card. F12 exits. Use synthetic pins only.

## Prepare an area on a computer

Use a dated [Geofabrik Southern Zone](https://download.geofabrik.de/asia/india/southern-zone.html)
OSM PBF. Check its published checksum. The example uses the 23 December
2026 source. Adjust the input name and date together for a new snapshot.
Keep data and generated files outside Git. The preparation steps need a
computer with [Osmium](https://docs.osmcode.org/osmium/latest/osmium-extract.html),
Python and the `osmium` package. The builder reads a local file and makes
no network requests.

```sh
repo=$PWD
source_pbf="$HOME/Downloads/southern-zone-261223.osm.pbf"
work=$(mktemp -d)
python3 -m venv "$work/venv"
"$work/venv/bin/python" -m pip install osmium==4.4.0
osmium extract -b 77.35,12.75,77.85,13.25 -s complete_ways --set-bounds \
  -o "$work/bengaluru.osm.pbf" "$source_pbf"
osmium check-refs "$work/bengaluru.osm.pbf"
"$work/venv/bin/python" "$repo/tools/maps/build.py" "$work/bengaluru.osm.pbf" \
  "$work/BLR.MAP" --date 2026-12-23
(cd "$work" && sha256sum BLR.MAP > SHA256SUMS && sha256sum -c SHA256SUMS)
export ATLAS_MAP="$work/BLR.MAP"
```

The default rectangle covers 77.35–77.85° E and 12.75–13.25° N, including
the airport and Electronic City. To prepare a smaller local area, pass
`--bbox WEST SOUTH EAST NORTH` to [the builder](../tools/maps/build.py).
Use spans in multiples of 0.005°, within the source extract. Roads may
continue beyond the boundary, so allow room for detours. Version one reads
one package at a time.

## Phone build and transfer

Build the [Maps profile](product-bindings.md) from the repository root.

```sh
platformio run -d firmware -e t-deck-pro-maps
```

The regular profiles retain their existing hardware settings. Select
`t-deck-pro-maps` for GPS and SD support. The build command only compiles.
Before an authorized device trial, preserve the current image and data and
verify the board and partition layout. On a compatible FAT microSD, keep a
backup of any prior file, copy the candidate under a temporary name and
compare its SHA-256 with the computer copy before renaming it to **BLR.MAP**
at the card root. Safely eject the card. An interrupted FAT rename may
require restoring the backup. The app opens the file for reading only.

Data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright),
available under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
The Maps menu names OpenStreetMap and shows the license URL. Browse and
navigation keep the credit and ODbL label visible above the controls.
When sharing an area package, include its data source, date, attribution
and license. Review the [database obligations](../THIRD_PARTY_NOTICES.md#openstreetmap-data)
for filtered or transformed data. Keep map data, personal pins and
firmware images out of Git.
