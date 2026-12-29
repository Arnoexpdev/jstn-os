# Messages on the T-Deck Pro

The [firmware guide](../firmware/README.md#messages) covers the controls.
Enable both switches in **Settings → Cellular** to send and receive.
The [shade](version-4-ad-hoc-mobile-improvements/notification-shade.md)
shows only the unread count. Switching Cellular off preserves the SMS choice.
Existing texts remain readable when SMS is off.
Saved contacts appear by name throughout Messages,
including the screen where the user confirms a send.

## What a recording can show

Each exact match in the active Contacts book uses the saved name. This
covers the inbox, conversation header and rows, details, delete prompt,
recipient entry, drafts, replies, errors and retry prompts. Typing a prefix
of a saved number conceals the matching prefix in the recipient field.
When Contacts cannot be read, Messages shows a private label, hides digits
in text and disables starting or replying until Contacts loads again.

Unsaved numbers and ordinary message text are visible. On-screen copies
of bodies and drafts mask complete saved digit strings, including common
spaces, dots, parentheses and hyphens. Masking precedes preview clipping
and reply context extraction. It cannot identify arbitrary reformattings,
partial numbers or other sensitive information. Use synthetic conversations
when filming. This display policy leaves the actual address, SMS payload,
stored records and Contacts editor unchanged.

## Conversation behavior

| Action | Result |
| --- | --- |
| Open Messages | Four rows per screen, newest activity first. Each preview comes from the latest stored entry. A star counts unread incoming texts. |
| Open a row | Show up to three texts in chronological order, focused on the first unread or the latest. The divider stays as a reading aid after the read state saves. |
| Press N or use Contacts → Message | Reuse the exact address's conversation or start a draft without saving an empty thread. Back returns to the originating list or contact. |
| Receive a text | Keep the selected conversation as the list reorders. Follow the latest when already there. When reading older texts, J jumps to the first unread. A draft for that peer stays open with a notice. |
| Send | Use the existing one-part GSM encoder and its 160-unit limit. Success shows the outgoing text in the thread. A definite failure keeps the draft. An uncertain outcome warns about duplicates before a retry. |
| Delete one text | Start with Cancel selected. Delete only the selected ID and retain incoming replay protection. The thread disappears when its last entry is removed. |

Grouping uses the stored address, including the leading plus. Identical
names and matching suffixes never combine threads. A plausible national
or international variant can display as a private number without assuming
a country or redirecting a reply. For a known recipient, entering from
Contacts selects the saved address directly. Times use UTC when the
record supplies a timestamp. Outgoing rows show the network outcome.

## Implementation and limits

The [index](../firmware/src/apps/conversation_index.h) stores one address
per conversation, order, counts, record IDs and byte-sized slot references.
The [history controller](../firmware/src/apps/history.h) rebuilds the index
at startup and on store changes. It validates a requested window against
record IDs before publishing up to four bodies. Moving within the window
and editing text require no storage scan. The LittleFS store holds up to
256 texts. Legacy NVS uses its existing 12-entry history. There is no
schema change, new worker or automatic eviction.

[Rendering](../firmware/src/apps/conversation_view.h) uses the shared
240×320 canvas. The top strip and footer have separate bounds. A completed
frame identifies only fully shown unread bubbles or the last details page.
The [controller](../firmware/src/apps/message_actions.h) persists their IDs
through the existing record service on the main loop. Previews, clipped
bubbles, skipped frames, failure, the shade, call overlays and status updates cannot
clear unread flags. A failed read-state write leaves the text unread.
The network service still records uncertainty before submit and never
retries automatically.

## Verification

After the [native build](native-tests.md), run the focused checks from
the repository root.

```sh
ctest --test-dir build/native -R 'conversations|headless_restart|shell_harness_completion|pixels|view_trace|sms' --output-on-failure
```

The [conversation tests](../tools/native/conversations_test.cpp) use
fictional contacts and a fake sender to check the displayed text and
original destination separately. They cover a full store, old unread
texts, duplicate names, duplicate-send protection, clipping and paging,
arrivals while writing, touch and keyboard. The [desktop route](desktop-preview.md)
also compares rendered drafts entered via both paths.

Physical e-paper behavior, latency with full storage and an authorized
two-way exchange still need device verification.
