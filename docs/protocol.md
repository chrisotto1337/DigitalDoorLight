# Messages between display, hub and app

English | [Deutsch](protocol.de.md)

Display and app never talk to each other directly. Both keep a WebSocket connection to
the hub. The hub holds the state and sends every change to everyone.

Message types and field names are German, as in the code. The tables translate them.

## Connection

| Role | Address |
| --- | --- |
| Display | `wss://<hub>/ws/display?key=<DEVICE_KEY>` |
| App | `wss://<hub>/ws/app?key=<APP_KEY>` |

- Wrong key: HTTP 401, no connection.
- There is only one display. If a second one connects, the hub closes the first with
  code 4000.
- Heartbeat: the client sends the text `ping` every 30 seconds, the hub answers
  `pong`. Without a heartbeat for 75 seconds the display counts as offline.
- Right after connecting the hub sends `status`, a running `anfrage` (request),
  `nacht` (quiet hours), `sprache` (display language) and `party`. The display also gets
  `firmware`, the app gets `push_schluessel` (push key) and `geraet` (device). After a
  display restart its state is back immediately.

All other messages are JSON objects with the field `typ` (type). Times are
milliseconds since 1970 (Unix time). Colours are `gruen` (green), `gelb` (yellow) or
`rot` (red).

## From the app to the hub

| typ | Fields | Effect |
| --- | --- | --- |
| `status_setzen` (set status) | `farbe` (colour), `dauer_s` (seconds or `null`) | Sets the light. With `dauer_s` it returns to green by itself afterwards. If the colour stays the same, only the duration changes and `seit` (since) is kept. |
| `antwort` (answer) | `id`, `ja` (yes: `true` or `false`) | Answers the running request. |
| `nacht_setzen` (set quiet hours) | `an` (on), `von` (from), `bis` (to) as `"22:00"`, `zeitzone` (IANA time zone such as `Europe/Berlin`) | Sets the display's quiet hours. `von` and `bis` are local time at the door and may span midnight, but must differ. |
| `sprache_setzen` (set language) | `sprache` (ISO 639-1 code such as `en`) | Sets the display language. The app has its own language per device. |
| `party_setzen` (set party) | `an` (on: `true` or `false`) | Party mode. The display shows dancing figures instead of the status, requests are refused and quiet hours pause. |
| `log_abrufen` (fetch log) | none | The hub answers with `log`, `alle: true`. |
| `log_leeren` (clear log) | none | Deletes all log entries. |
| `push_anmelden` (subscribe) | `abo` in the format of `PushSubscription.toJSON()` | Registers this device for push. The app sends it on every connect, the hub keeps at most 10 devices. |
| `push_abmelden` (unsubscribe) | `endpoint` | Unregisters the device. |
| `push_test` | `endpoint`, `verzoegerung_s` (delay, 0 to 10) | Sends a test notification to this device after the delay. |

## From the display to the hub

| typ | Fields | Effect |
| --- | --- | --- |
| `anfrage` (request) | none | Starts a request. On green or during party mode the hub refuses. If one is already running, the display receives the same one again. |
| `abbruch` (cancel) | `id` | Cancels the running request. |
| `log` | `jetzt_s` (uptime now), `eintraege`: 1 to 20 of `uptime_s`, `stufe` (`info`, `warnung` warning, `fehler` error), `text` (cut to 200 characters) | Log entries. The hub converts uptime into time of day, so entries collected while offline get the right time. |
| `geraet` (device) | `strom` (power: `usb` or `akku` for battery), `akku_prozent` (0 to 100 or `null`), `firmware` (version or `null`) | Reports power supply and firmware, after every connect, on every change of power source and on battery at most once a minute when the level drops. |

## From the hub to display and app

| typ | Fields | Meaning |
| --- | --- | --- |
| `status` | `farbe`, `seit` (since), `bis` (until) | Current state of the light. `bis` is `null` when it does not return to green by itself. |
| `anfrage` (request) | `id`, `start`, `frist` (deadline), `rest_ms` | A request is running. `rest_ms` is the time left when sent, so the display needs no clock. |
| `antwort` (answer) | `id`, `ja` | The request was answered. |
| `frist_abgelaufen` (expired) | `id` | No answer within the deadline, 30 seconds by default. |
| `abbruch` (cancel) | `id` | The display cancelled the request. |
| `geraet` (device) | `online`, `zuletzt` (last seen), `strom`, `akku_prozent`, `firmware`, `firmware_neu` | App only: state of the display. `firmware_neu` is the version the hub offers. |
| `nacht` (quiet hours) | `an`, `von`, `bis`, `zeitzone`, `aktiv` (active), `wechsel` (next change) | Quiet hour settings, whether it is night now and when that changes. Sent on every change and at every switch. |
| `sprache` (language) | `sprache` | Display language, `de` by default. Sent on every change. A code the firmware does not know is shown in English. |
| `party` | `an` | Party mode on or off. Sent on every change. |
| `log` | `alle` (all), `eintraege`: `zeit`, `quelle` (`display` or `hub`), `stufe`, `text` | Apps only. `alle: true` replaces the list, otherwise new entries are appended. The hub keeps the last 300. |
| `firmware` | `version`, `md5` | Display only: this firmware is ready for an update. |
| `push_schluessel` (push key) | `schluessel` | App only: the hub's public VAPID key, base64url. |
| `push_status` | `endpoint`, `aktiv` | Sender only: reply to `push_anmelden` and `push_abmelden`. |
| `push_ergebnis` (push result) | `ok`, `grund` (reason) | Sender only: result of `push_test`, on failure with status and reason from the push service. |
| `fehler` (error) | `grund` (reason) | Sender only: the message was invalid or not allowed. |

## Example: a request

```
Display → hub   {"typ":"anfrage"}
Hub → all       {"typ":"anfrage","id":"6f1c…","start":1794772306245,"frist":1794772336245,"rest_ms":30000}
App → hub       {"typ":"antwort","id":"6f1c…","ja":true}
Hub → all       {"typ":"antwort","id":"6f1c…","ja":true}
```

An answer does not change the light itself. The display shows "Come in!" or "Not now"
briefly and then returns to the current status.

## Push notifications

The hub sends Web Push (RFC 8030) to all registered devices, encrypted according to
RFC 8291 and signed according to RFC 8292 (VAPID). The hub creates the key pair itself
on first use and keeps it. Only subscriptions from the push services of Apple, Google,
Mozilla and Microsoft are accepted.

| Occasion | Payload | Urgency | Valid for |
| --- | --- | --- | --- |
| new request | `{"art":"anfrage","id","start","frist"}` | `high` | until the deadline |
| deadline passed | `{"art":"verpasst","id","start"}` | `normal` | 6 hours |
| test | `{"art":"test"}` | `high` | 60 seconds |
| battery at or below 20 % | `{"art":"akku","prozent"}` | `normal` | 6 hours |

Request and missed request share the topic `anfrage`. If the request has not been
delivered when it expires, the push service replaces it with the missed one. If the
push service answers 404 or 410, the hub forgets the subscription.

The payload carries no text. The service worker writes the notification in the
language chosen in the app on that device.

## Update over Wi-Fi

The firmware is at `https://<hub>/firmware/tuerampel.bin?key=<DEVICE_KEY>`. Without a
valid display key the hub answers 401. The response carries the headers `x-MD5` and
`x-Firmware-Version`. The display checks the file against the MD5 sum from the
`firmware` message.
