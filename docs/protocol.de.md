# Nachrichten zwischen Display, Hub und App

[English](protocol.md) | Deutsch

Display und App sprechen nie direkt miteinander. Beide halten eine WebSocket-Verbindung
zum Hub, der Hub hält den Zustand und verteilt jede Änderung an alle.

## Verbindung

| Rolle | Adresse |
| --- | --- |
| Display | `wss://<hub>/ws/display?key=<DEVICE_KEY>` |
| App | `wss://<hub>/ws/app?key=<APP_KEY>` |

- Falscher Schlüssel: HTTP 401, die Verbindung kommt nicht zustande.
- Es gibt nur ein Display. Verbindet sich ein zweites, schließt der Hub das erste
  mit Code 4000.
- Lebenszeichen: Der Client schickt alle 30 Sekunden den Text `ping`, der Hub antwortet
  `pong`. Ohne Lebenszeichen für 75 Sekunden gilt das Display als offline.
- Nach dem Verbinden schickt der Hub sofort `status`, eine laufende `anfrage`, `nacht`,
  `sprache` und `party`, an das Display zusätzlich `firmware`, an die App `push_schluessel` und
  `geraet`. Nach einem Neustart des Displays ist der Zustand damit sofort wieder da.

Alle anderen Nachrichten sind JSON-Objekte mit dem Feld `typ`. Zeiten sind Millisekunden
seit 1970 (Unix-Zeit), Farben sind `gruen`, `gelb` oder `rot`.

## Von der App an den Hub

| typ | Felder | Wirkung |
| --- | --- | --- |
| `status_setzen` | `farbe`, `dauer_s` (Sekunden oder `null`) | Setzt die Ampel. Mit `dauer_s` springt sie danach von selbst auf Grün. Bleibt die Farbe gleich, ändert sich nur die Dauer, `seit` bleibt stehen. |
| `antwort` | `id`, `ja` (`true` oder `false`) | Beantwortet die laufende Anfrage. |
| `nacht_setzen` | `an`, `von`, `bis` (`"22:00"`), `zeitzone` (IANA, etwa `Europe/Berlin`) | Stellt die Nachtruhe des Displays ein. `von` und `bis` sind Ortszeit an der Tür und dürfen über Mitternacht reichen, aber nicht gleich sein. |
| `sprache_setzen` | `sprache` (Kürzel nach ISO 639-1, etwa `de`) | Stellt die Sprache am Display um. Die App hat ihre eigene Sprache je Gerät. |
| `party_setzen` | `an` (`true` oder `false`) | Party-Modus. Das Display zeigt tanzende Figuren statt des Status, Anfragen lehnt der Hub ab, die Nachtruhe setzt aus. |
| `log_abrufen` | keine | Der Hub antwortet mit `log`, `alle: true`. |
| `log_leeren` | keine | Löscht alle Einträge im Protokoll. |
| `push_anmelden` | `abo` im Format von `PushSubscription.toJSON()` | Meldet dieses Gerät für Push an. Die App schickt das bei jedem Verbindungsaufbau, der Hub merkt sich höchstens 10 Geräte. |
| `push_abmelden` | `endpoint` | Meldet das Gerät ab. |
| `push_test` | `endpoint`, `verzoegerung_s` (0 bis 10) | Schickt nach der Wartezeit eine Test-Mitteilung an dieses Gerät. |

## Vom Display an den Hub

| typ | Felder | Wirkung |
| --- | --- | --- |
| `anfrage` | keine | Startet eine Anfrage. Bei Grün lehnt der Hub ab. Läuft schon eine, bekommt das Display dieselbe noch einmal. |
| `abbruch` | `id` | Bricht die laufende Anfrage ab. |
| `log` | `jetzt_s` (Laufzeit jetzt), `eintraege`: 1 bis 20 mit `uptime_s`, `stufe` (`info`, `warnung`, `fehler`), `text` (auf 200 Zeichen gekürzt) | Protokoll-Einträge. Der Hub rechnet die Laufzeit in Uhrzeit um, auch nachgereichte Einträge bekommen so die richtige Zeit. |
| `geraet` | `strom` (`usb` oder `akku`), `akku_prozent` (0 bis 100 oder `null`), `firmware` (Version oder `null`) | Meldet Stromversorgung und Firmware, nach jedem Verbindungsaufbau, bei jedem Wechsel der Stromquelle und am Akku höchstens einmal pro Minute, wenn der Ladestand sinkt. |

## Vom Hub an Display und App

| typ | Felder | Bedeutung |
| --- | --- | --- |
| `status` | `farbe`, `seit`, `bis` | Aktueller Stand der Ampel. `bis` ist `null`, wenn sie nicht von selbst zurückspringt. |
| `anfrage` | `id`, `start`, `frist`, `rest_ms` | Eine Anfrage läuft. `rest_ms` ist die Restzeit beim Senden, damit das Display keine Uhrzeit braucht. |
| `antwort` | `id`, `ja` | Die Anfrage wurde beantwortet. |
| `frist_abgelaufen` | `id` | Keine Antwort innerhalb der Frist, Standard 30 Sekunden. |
| `abbruch` | `id` | Das Display hat die Anfrage abgebrochen. |
| `geraet` | `online`, `zuletzt`, `strom`, `akku_prozent`, `firmware`, `firmware_neu` | Nur an die App: Zustand des Displays. `firmware_neu` ist die Version, die der Hub anbietet. |
| `nacht` | `an`, `von`, `bis`, `zeitzone`, `aktiv`, `wechsel` | Einstellung der Nachtruhe, ob gerade Nacht ist und wann das wechselt. Kommt bei jeder Änderung und an jedem Wechsel. |
| `sprache` | `sprache` | Sprache am Display, Standard `de`. Kommt bei jeder Änderung. Ein Kürzel, das die Firmware nicht kennt, zeigt sie auf Englisch. |
| `party` | `an` | Party-Modus an oder aus. Kommt bei jeder Änderung. |
| `log` | `alle`, `eintraege`: `zeit`, `quelle` (`display` oder `hub`), `stufe`, `text` | Nur an Apps. `alle: true` ersetzt die Liste, sonst kommen neue Einträge dazu. Der Hub behält die letzten 300. |
| `firmware` | `version`, `md5` | Nur an das Display: Diese Firmware liegt zum Update bereit. |
| `push_schluessel` | `schluessel` | Nur an die App: öffentlicher VAPID-Schlüssel des Hubs, base64url. |
| `push_status` | `endpoint`, `aktiv` | Nur an den Absender: Antwort auf `push_anmelden` und `push_abmelden`. |
| `push_ergebnis` | `ok`, `grund` | Nur an den Absender: Ergebnis von `push_test`, bei Fehler mit Status und Grund des Push-Dienstes. |
| `fehler` | `grund` | Nur an den Absender: Die Nachricht war ungültig oder nicht erlaubt. |

## Beispiel: eine Anfrage

```
Display → Hub   {"typ":"anfrage"}
Hub → alle      {"typ":"anfrage","id":"6f1c…","start":1794772306245,"frist":1794772336245,"rest_ms":30000}
App → Hub       {"typ":"antwort","id":"6f1c…","ja":true}
Hub → alle      {"typ":"antwort","id":"6f1c…","ja":true}
```

Die Ampel selbst ändert sich durch eine Antwort nicht. Das Display zeigt "Herein!" oder
"Jetzt nicht" kurz an und kehrt dann zum aktuellen Status zurück.

## Push-Mitteilungen

Der Hub verschickt Web Push (RFC 8030) an alle angemeldeten Geräte, verschlüsselt nach
RFC 8291 und unterschrieben nach RFC 8292 (VAPID). Das Schlüsselpaar erzeugt der Hub beim
ersten Bedarf selbst und behält es. Angenommen werden nur Abos der Push-Dienste von Apple,
Google, Mozilla und Microsoft.

| Anlass | Inhalt | Dringlichkeit | Gültig |
| --- | --- | --- | --- |
| neue Anfrage | `{"art":"anfrage","id","start","frist"}` | `high` | bis zur Frist |
| Frist abgelaufen | `{"art":"verpasst","id","start"}` | `normal` | 6 Stunden |
| Test | `{"art":"test"}` | `high` | 60 Sekunden |
| Akku bei 20 % oder weniger | `{"art":"akku","prozent"}` | `normal` | 6 Stunden |

Anfrage und verpasste Anfrage tragen das Thema `anfrage`. Ist die Anfrage noch nicht
zugestellt, wenn sie verfällt, ersetzt der Push-Dienst sie durch die verpasste.
Meldet der Push-Dienst 404 oder 410, vergisst der Hub das Abo.

Der Inhalt enthält keinen Text. Der Service Worker schreibt die Mitteilung in der
Sprache, die auf dem Gerät in der App gewählt ist.

## Update über WLAN

Die Firmware liegt unter `https://<hub>/firmware/tuerampel.bin?key=<DEVICE_KEY>`. Ohne
gültigen Display-Schlüssel antwortet der Hub mit 401. Die Antwort trägt die Kopfzeilen
`x-MD5` und `x-Firmware-Version`. Das Display prüft die Datei gegen die MD5-Summe aus der
Nachricht `firmware`.
