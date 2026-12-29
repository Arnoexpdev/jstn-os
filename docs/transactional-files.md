# Transactional Files and ESP mount ownership

The Files interface separates the existing virtual file
contract, POSIX/VFS implementation and ESP setup operation. It preserves the
stored formats, data authority and first-use policy. It adds no database,
partition, fallback, GPIO/power behavior or production Linux persistence policy.

## Ownership and compatibility

| Location | Owns |
| --- | --- |
| [os/hal/files.h](../firmware/src/os/hal/files.h) | Existing `records::Status` and virtual `Files` API, without provider declarations or SDK/POSIX headers. |
| [records/files.h](../firmware/src/records/files.h) | Compatibility include for the neutral contract. Existing record/store/migration consumers retain this path. |
| [common POSIX record_files.h/.cpp](../firmware/src/platforms/common/posix/record_files.h) | Existing `records::LittleFsFiles` declaration and unchanged VFS method bodies, now in provider-owned source. The existing class name/signatures are retained. |
| [records/files.cpp](../firmware/src/records/files.cpp) | Empty compatibility translation unit. No duplicate implementation; native recipes now select the new provider CPP explicitly. |
| [platform/record_mount.cpp](../firmware/src/platform/record_mount.cpp) | ESP-only partition/blank validation, first-use format and VFS registration, compiled only with `ATLAS_LITTLEFS_PRODUCTION`. |
| [main.cpp initializer](../firmware/src/main.cpp) | Sole-owner composition: mount must succeed, then portable migration, diagnostics and readiness publication. |
| [records/migration.cpp](../firmware/src/records/migration.cpp) | Unchanged portable migration/marker operation through `Files`; no SDK or mount/format behavior. |

`Files` status values, virtual method order/signatures and destructor remain
unchanged. `open/read/write/close/discard/publish` retain their old behavior.
The VFS provider borrows a mount-path string that must outlive it; production
still uses the static `/atlasdata` literal. Constructing it or opening a Store
does not mount, format or create the containing directory.

The provider keeps the existing trusted-name/path-length, 0600 creation,
EINTR retry, fsync/close and same-filesystem rename semantics. This extraction
does not add directory-sync guarantees, containment hardening or a new host
filesystem lifecycle. 003-10 adds separate [private Linux providers](private-storage.md) with directory
sync/containment. This preserved ESP provider gains no stronger power-loss guarantee.

## ESP setup and migration order

The SDK block was copied from the accepted initializer without changing its
decision logic or diagnostic strings:

1. Find data partition `atlasdata`, subtype any. Require exactly address
   `0xc10000`, size `0x80000`, before any reads or writes.
2. Read sequential 1024-byte chunks. A read error stops setup. The first byte
   differing from `0xff` stops the erased scan and suppresses formatting.
3. Only a successful complete 512-chunk all-erased scan permits the existing
   first-use format call. A failed format stops setup.
4. Register `/atlasdata` with label `atlasdata`. The config remains zero-initialized:
   no format-on-mount-failure, read-only, dont-mount or grow-on-mount flags;
   explicit partition pointer stays null. Registration failure stops setup with
   the existing diagnostic. There is no format retry or fallback.
5. The actual initializer runs unchanged `migrateLegacy` only after mount success.
   Migration failure remains visible and readiness stays unpublished on cold
   boot. Success reports the same counts/migrated flag and publishes readiness.

The adapter does not run migration or open a Store itself. No unregister/cleanup
policy was added: migration failure retains the old registered-mount behavior.
No app/radio/SMS startup ordering changes. The initializer stays at its existing
setup call site; later shared-runtime extraction is 003-14.

NVS Contacts/preferences remain authoritative. Existing bounded LittleFS SMS/
calls, historical migration copies/marker and schema/CRC/IDs are unchanged.
See [storage authority](legacy-blob-port.md#current-authority-and-formats).
No actual partition was read, formatted, mounted or flashed during native tests.

## Verification in three reviewed slices

The card records each slice before advancing: contract/provider split, SDK
mount extraction, then actual initializer binding. Test inputs are synthetic.

- A pre-extraction probe captured the accepted provider/migration output:
  [contact records 74 B, messages 384 B, marker 20 B](../tools/native/fixtures/record_files.json).
  The [Files test](../tools/native/files_port_test.cpp) exercises temporary-directory
  open/write/sync/replace/discard/error behavior, missing mount directory without
  creation, migration/restart and missing committed-store failure, then compares
  every output byte. Legacy source blobs remain unchanged.
- [Mount/boot tests](../tools/native/mount_boot_test.cpp) use an isolated fake
  partition, SDK and Serial interface; no hardware APIs reach real devices.
  Thirteen mount cases check absent/wrong partitions, first/later read errors,
  fully/partially erased media including the last byte, first-use format failure,
  registration failure and stopping at the first non-erased byte. Every read's
  offset, size and partition are asserted; SDK flags and calls are checked.
- Sixteen [accepted boot traces](../tools/native/fixtures/storage_boot.json) also
  verify service diagnostics/readiness/markers, committed restart with unreadable
  legacy source, migration read failure and missing committed-store rejection.
  The fixture compiles the **actual current initializer**, generated from
  `main.cpp` at configure time, with private temporary-directory globals. It
  does not maintain a second implementation of production orchestration. This
  narrow [source seam](../tools/native/extract_storage_boot.py) deliberately
  fails if the function boundaries move; replace it with the shared runtime
  entry in 003-14.
- Existing synthetic LittleFS tests retain both 18-point legacy migration fault
  campaigns and all 11 update/replacement fault cuts. The audit's old “11 append”
  label referred to that update test; 003-08 additionally exercises genuine
  append at all 11 write/erase/sync cuts, checking committed-or-old state and
  stable next IDs after remount. No physical power interruption is inferred.

The fake SDK include path and production feature define are private to
`atlas_mount_check`. They never reach portable libraries or other tests. The
old fake NVS include remains private to its existing adapter unit test.
Boundary checks enforce these scopes. Migration/store/tombstone source bodies
are unchanged. Baseline native compilation keeps its flags; only the VFS
provider CPP source path changes in the record suite and documented recipe.

```bash
cmake -S . -B build/native
cmake --build build/native --parallel 4
ctest --test-dir build/native \
  -R '^(files_port|storage_mount|storage_boot|record_store)$' --output-on-failure
ctest --test-dir build/native --output-on-failure --parallel 4
```

There are 43 CTest entries, 50 individually compiled component headers and
90 compiler dependency units. The 16 interface pins use `003-09-r1`; the seven
prior Files/blob/platform-facing pins retain their bytes.
[Record service extraction](record-services.md) separates codecs from providers.
No provider or SDK header is owned/imported by the pure contract group. The
provider's directory and header are explicit in the manifest.

These tests simulate boot and mount. Verify the actual partition layout,
startup and recovery on compatible hardware before relying on the store.
