# A7682E transport

The [port contract](../firmware/src/cellular/modem_port.h) provides power,
key, time, overflow diagnostics and one UART stream. Its
[T-Deck Pro binding](../firmware/src/platform/modem_port.h) owns Serial1.
The controller is the only reader. Each poll consumes at most 256 bytes
and retains partial lines across ticks. The independent live probe builds
only for t-deck-pro-cellular-probe. Never attach it to the application UART.

## On-demand SIM data

The [Chat build](version-4-ad-hoc-mobile-improvements/chat.md) can request
registration while awake with Cellular and Mobile data on, independently of
SMS. [Packet](../firmware/src/cellular/packet.h) hands one operation at a
time from the TLS worker to the controller. Voice and SMS get scheduling
priority. The controller keeps reading time, SMS and voice notifications
during data commands. A call stops the Chat request. An active AT exchange
must finish or time out before reusing the UART.

The worker queries `AT+NETOPEN?`, cleans up stale sessions, selects
non-transparent mode and applies an explicit APN override or its removal
on context 1. With automatic APN it otherwise leaves the modem context alone.
After `NETOPEN` and `CIPOPEN` on TCP link 0, it sends counted binary chunks
with `CIPSEND` and reads up to 144 bytes at a time using `CIPRXGET` modes
4 and 3. Hex keeps received TLS bytes within the line parser. Both command
completion and socket events matter. Cleanup attempts `CIPCLOSE` and
`NETCLOSE`. See the [A76XX AT manual](https://df.mchobby.be/HAT-GSM-4G-A7682E/A76XX_Series_AT_Command_Manual_V1_04.pdf#page=286).

The [Chat worker](../firmware/src/platform/chat_transport.h) can reopen a
SIM connection once if the socket read or write fails during the initial
TLS handshake. It closes the old session, resets TLS, sets the same hostname
and verifies the new connection before constructing the HTTP header.
Expiry of the original 95-second budget, cancellation and certificate
failures block recovery. A failed HTTP transfer is never replayed.
Explicit APN overrides and call/SMS coexistence still need physical checks.

## Board sequence

| Phase | T-Deck Pro operation |
| --- | --- |
| Setup | Standby trial alone configures RI 7 input. Configure key 40 and rail 41 outputs, drive both low. |
| Start | Release key, configure DTR 8 output low, set 8192-byte receive buffer, open 115200 8N1 RX 11 TX 10, enable rail. |
| Probe | Key high at 10 ms and low at 60 ms, AT at 1060 ms in the scripted startup. |
| Stop | Release key, close UART, disable rail, restore DTR input. |

A command uses one text write followed by CR. SMS submission uses the PDU
followed by CTRL-Z. The original transport ignores short write counts.
A missing reply follows the existing transaction deadline and restart path.
A timed-out submitted message remains uncertain. Never infer non-delivery
or retry it automatically. Overflow resets the receive state and follows
the same reconnect backoff.

## Standby without service

On the standby-enabled profiles, the controller can enter battery Sleep
between commands when the SIM is absent or LTE is searching, denied or
unregistered. A stopped modem waiting for its retry can also sleep.
The timer continues to run the same controller. A future inbox scan
does not hold the display awake. After registration, the SMS service
must be ready. Pending sends, UART transactions, active or queued packet
operations, unread UART bytes and monitored calls still block entry.
With SMS off, wait for modem shutdown as before. See the
[device procedure](../firmware/README.md#sleep-with-sms-enabled).

## Offline checks

Build the native test tree, then run
`ctest --test-dir build/native -R 'modem|cellular|sms' --output-on-failure`.
Both normal and standby tests use the real board binding with an in-memory
[UART and pin trace](../tools/native/modem_fakes/Arduino.h).
The [transcript](../tools/native/modem_transport_test.cpp) uses synthetic
data, including a fictional phone number. No modem, SIM, network or user
messages are accessed. Physical registration, time, SMS and audio remain
separate acceptance checks.

## Controller lifetime

The [portable controller](../firmware/src/cellular/controller.cpp) owns
the session, receive buffer, transaction owner, reconnect timer and call
polling state. The board facade binds one product-lifetime port during
setup. SMS transport callbacks may be constructed before setup. Invoke
them only after binding. All calls run on the same cooperative owner.

The controller routes AT lines, prompts, network time and call notifications
to the existing parsers and callbacks. SmsService retains its existing SMS
sequence, persistence and outcome policy. The
[driver-only test](../tools/native/controller_test.cpp) supplies a memory
stream without Arduino headers. It exercises timer wrap, time notices,
voice arbitration, two empty call lists and a wake-query timeout.

## Telephony service

[Telephony policy](../firmware/src/apps/telephony.h) owns registration
intent, network time, message outcome handling, call overlays and screen
updates. Runtime samples outcomes before input. The product applies pending
phone actions before setting SMS intent and registration, then polls once,
consumes command errors and publishes only changed snapshots. The same
cooperative owner processes call observations and writes the completed
record synchronously when storage is ready.

Messages require opt-in and usable history. The durable profile also
requires ready storage. The existing bench flag is independent. A temporary
registration for automatic time (60 seconds from enabling), Diagnostics,
the voice page or a controlled call does not enable SMS. The standby trial
can keep its registration for sleep reconciliation. The Linux
[offline provider](../tools/native/offline_telephony.h) reports the modem
unavailable and refuses voice and SMS commands without opening any UART.

### Carrier date and time

The [decoder](../firmware/src/cellular/modem_clock.cpp) validates the full
`+CTZV` calendar, UTC seconds and signed quarter-hour offset. The controller
forwards this reading to the runtime only when the modem is ready.
The [clock service](../firmware/src/time/time.cpp) applies the offset once,
including a move to the prior or next day, then uses elapsed monotonic
milliseconds to advance through midnight. A partial notice, an RTC reply
alone or a notice during manual mode cannot replace the clock. The existing
60-second registration window ends on a valid sample or timeout. Later valid
notices can still synchronize the clock during an active session.

The [Cellular page](version-4-ad-hoc-mobile-improvements/README.md)
reads the service snapshot. Only the dedicated Cellular test requests
diagnostic registration. The SMS switch retains the original stored bit.
The [shade](version-4-ad-hoc-mobile-improvements/notification-shade.md)
shares the separate Cellular permission with Settings. Off suppresses the
Phone, diagnostics, standby, SMS and clock requests and clears reconnect
demand. The controller may clear the network snapshot before the rail
shuts down. Show **Stopping** until the session reaches idle. A call or
active SMS transfer prevents switching the modem off. Re-enabling permits
normal on-demand service and renews the automatic clock window.

### Live caller identity

The [voice parser](../firmware/src/cellular/bench_observation.cpp) reads
quoted digits, an optional leading plus and number type from incoming
`+CLIP` and existing `+CLCC` queries. Type 145 adds the international
prefix. CLI validity 1 marks a private caller. Other nonzero values,
missing data, malformed fields and overlong numbers yield no usable
number. The parser skips network-provided alpha tags. See the
[SIMCom A76XX command manual](https://files.waveshare.com/wiki/A7670E-Cat-1-GNSS-HAT/A76XX_Series_AT_Command_Manual_V1.09.pdf#page=185).

An unindexed ID can update only a ringing call. The single-call service
checks the call index and direction on later list rows, including identity
received after answer. A withheld ID clears the live number and stays
private through release. Repeated rings, waiting calls and other indices
cannot replace the controlled call. The production runtime reads the NVS
contact book at startup so the first call at Home can match.

The [caller lookup](../firmware/src/shell/shell.cpp) removes spaces and
hyphens before using the same [number comparison](../firmware/src/contacts/number_match.h)
as Contacts. Matching all digits, ignoring a leading plus, takes priority.
When there is no full match, it compares complete ten-digit Indian
numbers with or without a single `0`, `91`, `+91` or `0091` prefix.
The ten digits must start with a nonzero digit. Other international
prefixes and short suffixes cannot establish a match. If several older
contacts tie at the best match, identical names are displayed once.
Conflicting names fall back to the number. The [save check](legacy-blob-port.md#contact-number-uniqueness)
prevents new duplicates. Comparison never rewrites dialed numbers,
stored contacts or SMS addresses.

The live number clears on release or modem restart. Incoming IDs stay
out of diagnostics, drafts and durable call records.

Answer, decline and hang-up commands suppress repeated requests until
the state changes or the command fails. If the modem acknowledges the
command without a confirming state transition, the UI permits a retry
after 12 seconds. Acknowledgement alone never ends the call. The
registration policy, modem startup sequence and poll cadence are unchanged.

Incoming SMS queue behavior, call history, timestamps and missing peer
details still need testing with a live modem.
The [policy test](../tools/native/telephony_test.cpp) uses a scripted
clock, callbacks and generation changes. It cannot demonstrate registration,
live peer behavior, call audio or timing under hardware load.
