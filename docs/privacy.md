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

## Reporting a bug

Include the profile, hardware revision, power source, simulated or observed
network state, steps, expected behavior and observed behavior. For sleep
issues include whether the device was on USB and the keys pressed to wake it.
Use a minimal synthetic reproduction. Remove device addresses, SIM identifiers,
phone numbers, names, personal paths, locations and credentials before sharing
text or images. Review staged filenames and contents before committing.
