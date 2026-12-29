# Working on Atlas OS

Read the [project overview](README.md) and the relevant feature guide before
editing. Keep app logic and portable services separate from board-specific
bindings. Preserve unrelated local changes.

- Run the [native checks](docs/native-tests.md) for host changes. Keep the
  [component manifest](cmake/components.json), contract hashes, file map
  and fixtures consistent with the code. Verify expected behavior before
  changing a reference trace or image.
- Build affected [firmware profiles](docs/product-bindings.md) with
  PlatformIO. Verify the board, current layout, recovery image and explicit
  authorization before any write to a physical device. Obtain authorization
  before live calls, texts, paid requests or changes to device data.
- Follow the [privacy guide](docs/privacy.md). Use synthetic test data.
  Keep device identifiers, raw logs, backups and credentials out of Git.
- Update affected guides and report exact checks, distinguishing host tests,
  simulated behavior, firmware builds and physical device results. Record
  unresolved issues and ask before changing requirements or public interfaces.
- Obtain explicit permission before commits, pushes and releases.
