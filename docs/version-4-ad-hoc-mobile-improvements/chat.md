# Chat on the T-Deck Pro

[Mobile features](README.md) · Experimental `t-deck-pro-maps` firmware

Open **Home → Chat** for a fresh conversation. Press W twice from Messages
and then Enter, or scroll past Maps and tap Chat. The app connects directly
to OpenAI or Google Gemini. It has no access to contacts, location, SMS,
notes or a separate ChatGPT account history.

| Home | Conversation | History |
| --- | --- | --- |
| ![Chat between Maps and Extras](chat-home.png) | ![A short reply and page controls](chat-reply.png) | ![Five recent chats with delete controls](chat-history.png) |

The previews above and the OpenAI usage screens below show the original
Chat build. All previews use the shared 240 × 320 painter with simulated
readings and messages. No live Chat request was sent during verification.

## Choose a provider

| Switch providers | Google key and usage | Gemini conversation |
| --- | --- | --- |
| ![Provider choices with OpenAI active](chat-providers.png) | ![Gemini token counts and USB controls](chat-gemini-usage.png) | ![Example response in Chat](chat-gemini-reply.png) |

Open **Settings → AI → Provider**. Tap **Google Gemini** or **OpenAI**,
or use W/S and Enter. OpenAI is the default for existing phones. The
selection survives restart. You can use Gemini with just a Google API key.
Set up both keys once to change providers without a cable.

To switch after an error, tap the provider name at the top of **Chat**.
The phone keeps the draft, opens a fresh conversation with the new provider
and waits for **Send**. Read the draft before sending, especially if it
contains private information. Previously saved turns stay with the first
provider. Tap **History** after switching back to resume them. A pending
request must finish or stop before switching. Chat never resends a message
or forwards it to the other provider automatically.

Google lists [Gemini 3.1 Flash-Lite](https://ai.google.dev/gemini-api/docs/pricing#gemini-3.1-flash-lite)
with free input and output on eligible free-tier projects. Google may use
free-tier messages to improve its products. Avoid sensitive questions.
Check your [project tier](https://aistudio.google.com/projects) and
[current limits](https://aistudio.google.com/rate-limit) in AI Studio.
Choose a free-tier project without paid billing if you want to avoid API
charges. The phone cannot verify billing, remaining quota or eligibility.

## Connect the phone

1. In the new [Wi-Fi settings](wifi.md), open **Settings → Wi-Fi &
   Bluetooth → Wi-Fi** and turn on the switch. Choose a 2.4 GHz network.
   Type the password for a secured network and press **Enter** or tap
   **Connect**.
2. For a SIM, enable **Cellular** and **Mobile data** under **Settings →
   Cellular**. Data starts off, has its own shade switch and works independently
   of SMS. Leave **Access point (APN)** blank for automatic setup or supply
   the carrier's APN. An override accepts letters, digits, dots and hyphens.
   Clear and save to request removal on the next mobile connection. SIM data
   can incur carrier charges. Keeping the modem registered also uses power.
3. Chat prefers Wi-Fi with an IP address. Without it, Chat selects SIM data
   if enabled and registered. Otherwise the phone stays offline. A Wi-Fi
   connection alone cannot guarantee internet access. If a hotspot blocks
   requests, turn Wi-Fi off to deliberately try mobile data. Chat never
   resends a request automatically after a connection failure.

The Wi-Fi icon shows an X when the radio is on without a connection.
The LTE label appears while a data session is up. Wait for network time
before sending. Wi-Fi uses SNTP from `time.cloudflare.com` and `pool.ntp.org`.
Cellular uses a valid carrier time notice. The internal UTC clock is used
for certificate dates and usage. Editing the displayed clock cannot bypass
certificate checks. A SIM without time service may need Wi-Fi time first.

### If the secure connection fails

When the modem loses the socket during TLS setup, Chat can reconnect once
to the same provider before it sends an API key or prompt. This can use
a little more mobile data. It keeps the original time limit. Certificate
errors stop the connection immediately.

| Notice | What to do |
| --- | --- |
| Waiting for network time | Wait for registration, or connect to Wi-Fi for a time update. |
| SIM TLS failed or SIM link lost | Check signal or try a trusted Wi-Fi connection. Your key can stay on the phone. |
| Check network time or cert dates | Let Wi-Fi synchronize UTC. The certificate must also be within its valid dates. |
| Certificate not trusted or not verified | Try a trusted network. If the problem persists, check the provider and firmware trust store. |
| Reply lost or Send interrupted | The request may already have reached the provider. Check usage before sending again. |

## Provision a key

**The phone stores keys, Wi-Fi passwords and chats unencrypted.** A person
with device or flash access could recover them. OpenAI's [key safety guidance](https://help.openai.com/en/articles/5112595-best-practices-for-api-key-safety)
recommends keeping keys on a server. Jstn OS uses on-device storage.
Keep the phone and USB computer trusted. Never
put a key in the firmware, chat, source tree, terminal command or serial log.

1. Create a dedicated key for the selected provider.
   - **Google Gemini** — create a [key in Google AI Studio](https://aistudio.google.com/apikey).
     Check the [key requirements](https://ai.google.dev/gemini-api/docs/api-key)
     and project access. Newly created keys can take a minute to work.
   - **OpenAI** — create a restricted API project key with access to create
     Responses. Check [API billing](https://platform.openai.com/settings/organization/billing/overview)
     and any [eligible Pro credits](https://help.openai.com/en/articles/20001626-api-credits-benefit-for-eligible-chatgpt-subscriptions).
     Chat on the phone cannot sign in with a ChatGPT subscription.
2. Connect the phone with a USB data cable and close any serial monitor.
   From the repository root in an interactive terminal, run the command
   for your provider using the PlatformIO environment with pyserial.

   ```bash
   # Google Gemini
   .venv/bin/python tools/import_chat_key.py --provider gemini
   # OpenAI (also the default when --provider is omitted)
   .venv/bin/python tools/import_chat_key.py --provider openai
   ```

   The [helper](../../tools/import_chat_key.py) automatically selects a
   single `Jstn OS Gadget`. It also recognizes the previous USB name and
   stops if it finds more than one matching phone. If detection fails, check
   that the phone is awake and disconnect other phones. To specify a port
   manually, run `.venv/bin/python -m serial.tools.list_ports -v` and insert
   the phone's actual port immediately after `import_chat_key.py`.

3. While the terminal is waiting, open **Settings → AI → Provider** on
   the phone, choose the same provider and tap **Import key by USB**
   or **Replace key by USB**. The phone waits 60 seconds. Back cancels.
4. Wait for **project key (hidden)** in the terminal, paste the key and
   press Enter. No characters appear. The helper checks the phone's
   provider before prompting and checks again before sending the key.
   The handshake identifies the import mode but cannot authenticate a USB
   device. **Key saved** confirms local storage only.
   Use **Clear key → Delete** to remove only the selected
   provider's key. Saved chats and counts remain.
   Revoke retired or exposed keys in the API dashboard. Local removal and
   firmware rollback cannot revoke a key or securely erase old flash pages.

## Ask and resume

- Enter a question of up to 320 printable ASCII characters. Press Enter or
  tap **Send**. Use **Stop** to cancel. Calls, sleep and losing the active
  connection also interrupt a request. The draft stays in Chat on failure.
  Leaving Chat or choosing another conversation discards an unsent draft.
  An interrupted request may still be billed.
- Use **<** and **>** to page through a reply or earlier turns. With an empty
  input and multiple pages, Enter switches to W/S reading and back to typing.
- Open **History** or press Backspace with an empty input. Choose **New chat**
  or a title using W/S and Enter. **Del** or D opens a confirmation with
  Cancel selected. A successful reply moves its conversation to the top.
  Each provider has five slots. A sixth conversation replaces that
  provider's least recently updated one only when
  a reply is successfully saved. Each keeps its four latest question and
  answer pairs. You can read or delete saved chats offline.
- A storage error blocks further sends until Chat can reopen the records.
  A failed save may leave the newest answer visible only in memory. Preserve
  the data partition for diagnosis if reopening fails.

## Usage and rate limits

| Quick settings | Settings → AI | Rate limits and all-time usage |
| --- | --- | --- |
| ![Independent mobile data switch](chat-shade.png) | ![Monthly requests, tokens and estimate](chat-usage.png) | ![Last request and token allowances](chat-limits.png) |

Select AI at the bottom of [Settings](chat-settings.png). For each provider
the phone counts responses with reported usage by UTC calendar month and
across all its keys on this phone. Missing replies and other clients can
make local totals incomplete. Gemini output includes reported thinking
tokens. Use Google AI Studio to check quota and costs.

Only OpenAI shows an estimate. It uses [GPT-6 Luna standard text pricing](https://developers.openai.com/api/docs/models/gpt-6-luna)
as of 27 December 2026. Per million tokens the calculation uses USD 0.10
for input, 0.01 for cached input, 0.125 for cache writes and 0.50 for output.
It does not adjust for pricing changes or account discounts.

The OpenAI [rate limits](https://developers.openai.com/api/docs/guides/rate-limits)
screen shows remaining requests and tokens, maxima and reset intervals at
the last response. Missing headers show dashes. These values are a snapshot
and clear on restart or provider change. Check [API Billing](https://platform.openai.com/settings/organization/billing/overview)
for real credits, grant expiry and charges.

## Implementation and recovery

- The [service](../../firmware/src/online/service.h) handles routing,
  cancellation, usage and [history](../../firmware/src/online/history.h).
  The [board binding](../../firmware/src/platform/internet.cpp) uses PSRAM.
  Other builds and failed PSRAM allocation leave the internet screens hidden.
- A single [worker](../../firmware/src/platform/chat_transport.h) uses the
  selected provider for the socket, TLS hostname, headers and decoder.
  OpenAI uses `POST /v1/responses` on `api.openai.com` with bearer auth,
  `gpt-6-luna`, reasoning effort `none` and `store: false`.
  Gemini uses [generateContent](https://ai.google.dev/api/generate-content)
  on `generativelanguage.googleapis.com` with the `x-goog-api-key` header
  and `/v1beta/models/gemini-3.1-flash-lite:generateContent`. The worker verifies the SDK
  trust bundle, hostname and peer dates before sending the key. Both
  Wi-Fi and the [SIM transport](../modem-transport.md#on-demand-sim-data)
  use this path. The [request](../../firmware/src/online/http.h) includes
  only text instructions, up to four pairs from the selected conversation
  and the new prompt. Both cap output at 256 tokens. A 20 KiB buffer bounds HTTP
  bodies. The [decoder](../../firmware/src/platform/chat_response.h) keeps
  up to 1,536 display bytes, substituting `?` for unsupported characters.
- The [account binding](../../firmware/src/platform/chat_account.h) saves
  the choice in NVS `ai_provider1`. OpenAI retains `ai_key1`, `ai_usage1`
  and the `ATLAS-KEY1` USB handshake. Google uses `gem_key1`, `gem_usage1`
  and `ATLAS-GEM1`. Network records are unchanged. LittleFS retains OpenAI
  slots `chat1_0` through `chat1_4` and adds `gem1_0` through `gem1_4` on
  demand. Each contains 7,468 data bytes plus a four-byte checksum.
  Updates publish `chat1_tmp` or `gem1_tmp` after write and sync. Deletion publishes
  an empty record. Sequence numbers order conversations across clock changes.
  Existing contacts, SMS, notes, maps and partition layouts are unchanged.
- Disable data and Wi-Fi to disconnect. Before an authorized rollback,
  remove credentials for both providers and revoke the keys. Preserve a
  matching copy of the installed app and partition table in private storage.
  Restoring the previous app leaves the new records on flash.

## Verification

The [native test guide](../native-tests.md#chat-and-internet) covers
offline reproduction with synthetic requests and responses.

### Pending checks

With separate approval, verify USB import with disposable keys, reboot persistence,
Wi-Fi connection and time, a small request to each provider on authorized networks,
the real usage headers, SIM APN and call/SMS coexistence, cancellation,
standby, battery and memory behavior with Maps. Test forgetting networks,
clearing the key and deleting chats. Keep identifiers, credentials and real
chat content out of test logs.
