# Legacy blob port and storage authority

The [blob port](../firmware/src/os/hal/blob_store.h) separates the keyed-blob
declarations from the platform path. It preserves the global function contract,
stored bytes and existing authority; it introduces no runtime storage manager,
new database, migration, dynamic injection API or physical operation.

## Contract and binding

| Location / target | Responsibility |
| --- | --- |
| [os/hal/blob_store.h](../firmware/src/os/hal/blob_store.h), `atlas_blob` | Existing `storage::ReadResult`, `read`, `write`, `capacity` contract; SDK-free. |
| [storage_capacity.h](../firmware/src/os/hal/storage_capacity.h) | Existing two-field entry-count DTO, isolated so Statistics need not import blob operations. |
| [platform/nvs_store.h](../firmware/src/platform/nvs_store.h) | Compatibility include for the unchanged SDK adapter and existing product consumers. |
| [platform/nvs_store.cpp](../firmware/src/platform/nvs_store.cpp) | Existing ESP provider, unchanged implementation/namespace/commit behavior; selected by existing PIO filters. |
| [native fixture provider](../tools/native/headless/fixture_storage.cpp), `atlas_blob_fixture` | Test-only memory backend, explicitly linked to the shell harness and blob-port check. No filesystem, SDK or device access. |

Contacts, preferences and legacy SMS history implementation files include the
neutral contract directly. `shell/statistics.h` imports only the capacity DTO.
No monitored domain header/source reaches the platform wrapper. Existing main
and SDK-adapter calls keep their old include path and function names. There is
one backend definition per final executable; the contract/domain targets do not
select a fake or SDK provider themselves. Remaining codec/controller separation
is later work; [dependency boundaries](native-boundaries.md) record the graph.

## Preserved semantics

- `read(key, buffer, size)` uses caller capacity and returns `ok`, `missing` or
  `error`. Only success updates `size`. Null key/buffer or zero capacity is an
  error. Missing is distinct from malformed content or backend failure.
- `write` rejects null key/data or zero length. The ESP adapter opens namespace
  `atlas001`, sets the blob and returns true only when commit succeeds, closing
  its handle on the existing paths. It does not erase, format or fall back.
- `Capacity` keeps the same `size_t freeEntries/totalEntries` fields and defaults.
  `totalEntries == 0` means unavailable. The existing formatter also rejects
  free entries greater than total; the memory fixture reports unknown capacity.
- Contacts/history retain their existing in-memory state on failed replacement;
  preferences retain their existing load defaults and toggle rollback/error
  policy. No claim of stronger durability than the actual backend is added.

The native memory backend models atomic fixture writes and fault injection;
it is not proof of production Linux persistence or physical NVS durability.
003-10 adds [private host persistence](private-storage.md) through explicit binding.
The fixture remains in memory; product runtime composition is later work. Physical write/erase/durability testing
still requires its own authorization.

## Contact number uniqueness

[Contacts](../firmware/src/contacts/contacts.cpp) validates fields, then
checks inserts and edits against the current book before allocating an ID
or committing a blob. An edit excludes its own ID. Exact digit matches and
complete Indian number equivalents use the [same rules as caller ID](modem-transport.md#live-caller-identity).
The result `ChangeResult::duplicate` leaves the book, next ID and saved
bytes unchanged. The editor retains the draft and displays **Number already
saved**. Editing clears the warning. Different numbers can share a name.

Loading, migration and deletion still accept older books with repeated
numbers. No background cleanup or schema change runs. To resolve a conflict,
edit the number or delete the unwanted entry in Contacts.

## Current authority and formats

| Data / profile | Authority and compatibility |
| --- | --- |
| Contacts when used by embedded product | NVS `atlas001`, key `contacts_v1`; version 1, existing limits/IDs/name/number encoding. |
| Preferences when used by embedded product | NVS `atlas001`, key `preferences`; existing two-byte version/flags, including the original bit 3 for Settings → Cellular → SMS. |
| Legacy/default SMS history | NVS `atlas001`, key `sms_v1`; existing v1/v2 decoding and current v2 write layout/limits. The key name stays v1. |
| `ATLAS_LITTLEFS_PRODUCTION` SMS/calls | Existing bounded records on the existing `atlasdata` LittleFS partition, with current migration/uncertainty/ID behavior. No mount/format/partition change. |
| Cellular permission | Separate `atlas001` key `cell_power`. One byte, 0 for blocked or 1 for allowed. Missing preserves the original on-demand policy. A malformed or unreadable value blocks modem use and reports a read error. |
| LittleFS migration copies of Contacts/preferences | Existing historical copies/markers; not promoted to authority. Contacts/preferences remain NVS. |
| Bench/probe data | Existing separate fixture keys and guards unchanged; SD remains diagnostic/fixture scope. |
| Native shell/blob fixtures | Synthetic in-memory maps for the current process only; no production authority or on-disk persistence. |

Legacy and record limits, schemas and all 19 product profiles are retained.
This port does not reconcile data for an incompatible older app rollback.

## Verification

Before extraction, a private probe ran the accepted 003-06 codecs with synthetic
Ada Example/all-enabled preferences/uncertain outgoing SMS. Their complete
encoded bytes are pinned in [legacy_blobs.json](../tools/native/fixtures/legacy_blobs.json):
Contacts 60 bytes, preferences 2 bytes and SMS 362 bytes. The new
[blob-port check](../tools/native/blob_port_test.cpp) links the existing component
libraries with the explicit memory provider, exercises missing/error/short read,
invalid buffers, failure rollback/reload, corrupt content, v1 SMS compatibility
and unknown capacity, then compares real codec bytes to those captured fixtures.

The existing `storage` suite still compiles the real NVS adapter against its
target-private fake SDK. It covers missing/open/read errors, length semantics,
set/commit failures, old committed bytes and unavailable capacity. It never
links the memory backend. Other existing suites retain their own private fake
implementations and sanitizer modes, using the neutral contract includes.

```bash
cmake -S . -B build/native
cmake --build build/native --parallel 4
ctest --test-dir build/native -R '^(storage|settings_contacts|sms|blob_port)$' \
  --output-on-failure
ctest --test-dir build/native --output-on-failure --parallel 4
```

There are 43 CTest entries. All 50 monitored component headers compile separately
under standard C++11; the 18-target DAG and actual compiler dependencies reject
all former platform include exceptions. The 16 pinned interfaces now use
revision `003-09-r1` after the [record service extraction](record-services.md). Firmware profiles, code/data sections and artifact sizes
are compared against the accepted parent; full BIN/ELF identity can change with
debug locations. Native fixtures do not demonstrate device behavior.
