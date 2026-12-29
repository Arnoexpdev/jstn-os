# Private host storage

003-10 adds explicit `atlas_linux_files` and `atlas_linux_blob` providers in
[platforms/linux](../firmware/src/platforms/linux/private_files.h). These use the
existing Files/blob contracts and codecs. They are synthetic native persistence
bindings, not a complete OS runtime. Both x86-64 and ARM64 Linux use the same
implementation; macOS is an additional development check. No device data import,
ESP runtime change, database, schema change or production archive is included.

## Composition and containment

Construct `hoststorage::PrivateFiles` with an existing absolute canonical directory
owned by the effective user with mode 0700. The provider creates no directories
and never formats, repairs or falls back. Every path component is opened relative
to a directory descriptor with `O_NOFOLLOW`; symlinks, relative paths, empty/dot
components and traversal are rejected. A nonblocking exclusive advisory directory
lock enforces one cooperating owner. Keep separate directories for blobs and
records; release any blob binding before destroying its provider.

Names have 1–63 ASCII letters/digits/dots/underscores/hyphens and cannot begin
with a dot. Operations remain relative to the pinned directory descriptor.
Existing files must be regular, owned by this user, mode 0600 and have exactly
one hard link. Symlinks, FIFOs, directories, hard links and permissive files are
rejected before truncation; opens also verify the resulting descriptor. New files
are requested with mode 0600, subject to umask; an incompatible mode fails closed.
Descriptors are close-on-exec, instance-owned and limited to 16 simultaneous
handles. Publishing while either name has an open writing handle is a conflict.
This is single-owner persistence, not protection against a hostile process with
the same user identity modifying directory entries outside the advisory lock.

Link `atlas_linux_blob` instead of the memory/NVS provider and explicitly call
`hoststorage::bindBlobFiles(&files)` before domain load/save. A second active
binding is refused. Unbind with `bindBlobFiles(nullptr)` before provider teardown.
No default filesystem path is selected. Blob keys are 1–15 ASCII alphanumeric or
underscore characters, matching existing NVS keys; committed names end in `.blob`
and staging names in `.tmp`. Payloads remain exact codec bytes with no envelope.
A host-only 65,536-byte bound exceeds all current legacy blobs. Reads preserve
caller bytes and length on failure, including insufficient buffers and failed
close. NVS capacity remains explicitly unknown (zero entry counts).

## Commit and error semantics

A transaction writes its staging file, syncs/closes it, then publishes through
same-directory `renameat` followed by parent-directory `fsync`. Publish also
reopens and syncs the stage, so `close(false)` cannot silently skip the data sync.
The caller must stage writes; writing an already committed name directly truncates
it, as in the existing Files interface. Reads retry EINTR and report short EOF
through `received`; the unchanged record helper converts a required short read
into `corrupt`. Writes handle partial progress/EINTR; zero progress fails. A failed
sync or close is reported. Close is actually attempted once and never retried,
including after EINTR; handles are retired even on failure.

Missing, invalid, full/quota, permission/read-only, unavailable, conflict and IO
statuses remain distinct where the existing Files contract supports them. Blob
errors collapse to its existing missing/error/false contract. Failure before
rename leaves the committed file unchanged. Failure after rename (directory sync)
returns failure although the new committed bytes may already be visible: durability
is uncertain. Reopen/reconcile before further policy decisions; no automatic
rollback, resend or success inference. The provider does not change OS policy.

Discard is best-effort through the existing void interface; it does not promise
durable deletion or expose unlink failures. Normal completed/failed transactions
remove their stage. Abrupt process death can leave an uncommitted stage, which
readers never import and the next transaction with that name replaces. There is
no directory-wide cleanup or deletion of unknown files. Directory fsync must be
supported and honored by the filesystem/storage stack; unsupported sync fails.
The tests establish syscall ordering, restart visibility and error behavior, not
physical power-loss durability, filesystem qualification or Pi acceptance. macOS
uses POSIX fsync, without claiming stronger platform-specific full-media flush.

## Verification and rollback

[PrivateStorage.cmake](../cmake/PrivateStorage.cmake) adds three CTest entries:
`private_storage`, `private_record_services`, `private_migration`. The first uses
private disposable directories, ASan/UBSan, real permission/symlink/hardlink/FIFO
checks, bounded handles and deterministic injected syscall errors. Six abrupt
child exits cover open/write/file-sync/close/rename/directory-sync boundaries;
reopen sees old bytes before rename and new bytes after it. Error campaigns cover
full/quota, permission/read-only, unavailable, IO, EINTR, corrupt and short reads,
cleanup and exact publication ordering. Full/read-only filesystem errors are
injected; no disk is filled or remounted. Fault hooks belong only to this host
provider; with no hook all operations call the real syscalls.

The other entries reuse the existing migration/record fixture bodies with explicit
provider composition. Exact reference bytes cover Contacts/preferences/legacy SMS,
Contacts/messages/calls/tombstones files and migration markers. Stable IDs,
uncertainty, rereceive deduplication and 64 tombstones are checked unchanged.
The full native suite retains earlier capacity/CRC and transaction/archive faults.

All wildcard T-Deck Pro source filters explicitly exclude `platforms/linux/`.
The cellular probe already has an explicit allowlist. Native libraries are selected
by CMake links; the component checker covers both new providers and their isolated
headers without permitting a provider dependency in pure services. Existing
neutral interface pins and baseline compiler modes remain unchanged.
