# Working with test data

## Host builds

The native suites run with generated contacts, phone numbers, Wi-Fi networks,
messages and responses. Some examples exercise country prefixes, punctuation,
duplicate contacts and long names. Keep these fixtures synthetic. Never dial
test numbers or reuse a sample password. The display references in
[the pixel test](../tools/native/check_pixels.py) are generated frames.

Use a new, private directory for each [headless session](headless-runtime.md).
Use the simulated public example coordinates in [Maps](offline-maps.md)
when reporting routing issues. Leave personal pins and travel history on
the device.

## Device builds

The firmware reads saved provider keys and network credentials from local
storage. It does not require credentials at build time. The
[USB importer](../tools/import_chat_key.py) prompts for a key when needed.
Do not put keys in commands, source code, build flags or screenshots.
Read the [Chat storage warning](version-4-ad-hoc-mobile-improvements/chat.md#provision-a-key)
before enabling it. Revoke credentials that may have been exposed.

Full flash backups can contain contacts, messages, keys, conversations,
network credentials and saved locations. Keep them private. Treat diagnostic
logs and crash reports as sensitive even if a screen looked empty.

## Before sharing source

Keep live data outside the checkout. The [ignore rules](../.gitignore)
cover common files even if you copy them into a different directory.

- [Linux storage](private-storage.md) writes `.blob` and `.rec` files.
  An interrupted save can leave the same data in a `.tmp` file.
- The [SD fixture](../firmware/README.md#jstn-os-002-archive-diagnostic-export-and-cellular-fixtures)
  uses `AT15B001`. Keep the entire directory private, including `media.id`,
  `.arc` files and `diag-0.txt` or similar exports.

Before committing, review the paths and staged contents locally.

```sh
git status --short --untracked-files=all
git diff --cached
git ls-files --cached --ignored --exclude-per-directory=.gitignore
```

The last command lists tracked files that match ignore rules. Review any
output before sharing. Check screenshots for visible data and embedded
metadata. If a credential has been committed, revoke it and review the
affected history. Adding an ignore rule cannot remove previous copies.

To package a reviewed commit, run this from the repository root and choose
a new output filename outside the checkout.

```sh
git archive --format=zip --prefix=jstn-os/ -o ../jstn-os-source.zip HEAD
```

This includes tracked files from that commit and leaves out local edits,
untracked files and the Git history.

## Reporting a bug

Include the profile, hardware revision, power source, simulated or observed
network state, steps, expected behavior and observed behavior. For sleep
issues include whether the device was on USB and the keys pressed to wake it.
Use a minimal synthetic reproduction. Remove device addresses, SIM identifiers,
phone numbers, names, personal paths, locations and credentials before sharing
text or images. Review staged filenames and contents before committing.
