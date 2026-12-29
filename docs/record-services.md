# Portable record codecs and services

003-09 separates dependencies in three reviewed slices. Production source remains
under `firmware/src`; CMake and PlatformIO compile the same implementations.
See [build boundaries](native-boundaries.md) and [native tests](native-tests.md).

## Ownership and compatibility

| Layer | Canonical sources | Binding and preserved behavior |
| --- | --- | --- |
| DTOs | `contacts/types.h`, `messages/types.h`, `cellular/call_types.h`, `records/types.h` | Existing values, limits and layouts; old public headers forward |
| Codecs | `contacts/codec.cpp`, `messages/codec.cpp`, `cellular/call_codec.cpp`, `records/codecs.h` | Pure `atlas_record_codecs`; existing validation and encoding bodies |
| Transaction machinery | `records/store.h`, `records/file.h`, `records/wire.h` | Pure `atlas_record_store`; identical Store template, Files RAII and wire helpers |
| Inbox/tombstones | `records/inbox.h`, `records/tombstones.*` | Same stable IDs, full scans, deduplication and 64-entry FIFO |
| SMS record port | `messages/sms_records.h`, `records/sms_records.h` | Same virtual interface/adapter, independent of SmsService and blob storage |
| SMS protocol | `messages/sms_pdu.*` | Pure `atlas_sms_protocol`, neutral message types |
| Legacy services | `contacts/contacts.cpp`, `messages/history.cpp`, `messages/sms_service.cpp` | Portable service groups retain explicit abstract blob linkage and existing dual SMS modes |
| Migration | `records/migration.cpp` | `atlas_migration` explicitly binds legacy readers, wire/Files and store |
| Archive/export | `archive/archive.cpp`, `diagnostics/export.cpp` | Pure `atlas_archive`; fixture/probe only, no product integration |

The old `atlas_records` grouping is replaced by core store and explicit migration
targets. Neither codec nor core-store link requires the legacy backend or modem
controller. A final product/fixture chooses its Files/blob providers. Service-role
checks forbid importing provider/transition groups. Pure groups also reject service
imports. No global fake SDK includes or implicit provider are introduced.

Contact capacity remains 32 with NVS authoritative; no migration copy is promoted.
Production SMS remains 256, tombstones 64, record page eight and legacy message window 12. Existing versions,
CRC/full-scan checks, IDs, transaction/rename/recovery policy and migration marker
are preserved. Uncertain status is persisted before submit; no automatic resend is
introduced. The [conversation index](messages.md) and four-record staging area
are static and owned by the cooperative runtime.

## Verification and remaining gates

`record_codecs` compares the accepted pre-split 50/360/360/43-byte payloads in
[codec fixture](../tools/native/fixtures/record_codecs.json). `record_services`
compares pre-regrouping 74/752/67/524-byte records in
[service fixture](../tools/native/fixtures/record_services.json), including stable
IDs, dedupe, delete/rereceive, uncertain-before-submit and 64-entry FIFO eviction.
The latter links only core store/codecs and an explicit private temporary POSIX
provider. No real user data is read. Existing fixtures retain full-capacity/CRC,
18+18 migration cuts, 11 update and 11 append cuts, 48 archive-copy and 32 reclaim
cuts. Old Files bytes and mount/actual-boot goldens remain identical.

Use the [native tests](native-tests.md) to check persistence and migration.
Near-full store latency, task stack usage and modem polling gaps need board tests.
