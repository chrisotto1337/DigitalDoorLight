# DigitalDoorLight

[English](README.md) | Deutsch

Eine Türampel: Ein LILYGO T-Display S3 AMOLED an der Tür zeigt Grün, Gelb oder Rot.
Gesteuert wird es vom iPhone. Wer vor der Tür steht, kann per Tipp auf das Display
anfragen, ob er rein darf.

## Stand

Meilenstein 1 bis 7 sind erledigt und am Gerät getestet. Meilenstein 8, der Akku als
Puffer, ist gebaut, aber standardmäßig aus (siehe "Laufzeit am Akku"). App und Display sprechen
Deutsch und Englisch, weitere Sprachen lassen sich ergänzen (siehe "Sprachen").

- Hub und App: https://tuerampel-hub.chris-otto.workers.dev, Testseite unter `/test`.
  Einrichtung und Betrieb: [hub/README.de.md](hub/README.de.md).
- Push-Mitteilungen einschalten: [hub/README.de.md](hub/README.de.md#mitteilungen).
- Nachrichten zwischen Display, Hub und App: [docs/protocol.de.md](docs/protocol.de.md).

![Die sechs Screens](docs/m1-screens.png)

Das Bild stammt aus einem Rendering des Firmware-Codes am Rechner. Am Gerät
getestet am 15.11.2026: Anzeige, Tipp und Countdown laufen.

Neu in M3: Verbindungsaufbau, laufende Anfrage, keine Antwort und die Anzeige
ohne Verbindung.

![Neue Screens in M3](docs/m3-screens.png)

| Nr. | Ziel | Stand |
| --- | --- | --- |
| M1 | Display zeigt alle Zustände | erledigt |
| M2 | Cloud-Hub steht | erledigt |
| M3 | Display hängt am Hub | erledigt |
| M4 | iPhone-App steuert die Ampel | erledigt |
| M5 | Anfrage bei offener App | erledigt |
| M6 | Push-Mitteilung | erledigt |
| M7 | Dauerbetrieb an der Tür | erledigt |
| M8 | Akku als Puffer | gebaut, aus bis ein Akku eingebaut ist |
| Zusatz | Deutsch und Englisch in App und Display | gebaut, Test offen |

## Hardware

- LILYGO T-Display S3 AMOLED, 1,91 Zoll, 240 x 536 Pixel, Touch-Version
- USB-C-Kabel mit Datenleitung
- Optional für M8: LiPo-Akku 3,7 V mit JST-Stecker, 1,25 mm Raster, 2 Pole. Vor dem
  Einstecken die Polung mit der Beschriftung auf der Platine vergleichen, die Stecker
  sind nicht einheitlich belegt. 1000 mAh oder mehr.

## Firmware aufspielen

1. [VS Code](https://code.visualstudio.com) installieren, darin die Erweiterung
   "PlatformIO IDE".
2. Dieses Repository klonen und in VS Code den Ordner `firmware` öffnen, nicht das
   Hauptverzeichnis.
3. Im Ordner `firmware/include` die Datei `secrets.example.h` kopieren, die Kopie
   `secrets.h` nennen und darin WLAN-Name, WLAN-Passwort und den Display-Schlüssel
   eintragen. Der Schlüssel ist derselbe wie im GitHub-Secret `HUB_DEVICE_KEY`.
   `secrets.h` kommt nicht ins Repository.
4. Das Board per USB-C anschließen.
5. In der PlatformIO-Leiste unten auf den Pfeil "Upload" klicken. Der erste Lauf
   lädt Compiler und Bibliotheken und dauert einige Minuten.

Auf der Kommandozeile geht dasselbe mit `pio run -t upload` im Ordner `firmware`.

Beim ersten Start speichert das Board WLAN und Display-Schlüssel aus `secrets.h` in
seinem Flash. Danach braucht es kein Kabel mehr: Jede Änderung an `firmware/` auf
`main` baut GitHub, der Hub bietet sie an, das Display holt sie sich über WLAN. Die
Firmware von GitHub enthält keine Geheimnisse, das Board nimmt seine gespeicherten.

Ein eigener Build mit nicht eingecheckten Änderungen heißt zum Beispiel
`a1b2c3d4e5+lokal`. So eine Firmware ersetzt das Board nicht von selbst, bis wieder
eine saubere Fassung per Kabel draufkommt.

## Was die Firmware tut

- Nach dem Start erscheint "Verbinde mit dem WLAN", dann "mit dem Hub". Sobald der
  Hub antwortet, zeigt das Display den aktuellen Status.
- Ändert die App oder die Testseite den Status, folgt das Display sofort.
- Bei Gelb oder Rot schickt ein Tipp aufs Display eine Anfrage. Der BOOT-Taster auf
  der Platine wirkt wie ein Tipp.
- Während der Anfrage läuft ein Countdown von 30 Sekunden. "Abbrechen" unten bricht
  sie ab, ein Tipp auf den Rest des Displays nicht.
- Die Antwort erscheint als "Herein!" oder "Jetzt nicht", ohne Antwort als
  "Keine Antwort". Nach 6 Sekunden oder einem Tipp kehrt das Display zum Status zurück.
- Ohne Verbindung zeigt das Symbol oben rechts ein durchgestrichenes WLAN, das Feld
  unten sagt "Offline, bitte klopfen". Die Verbindung baut sich von selbst neu auf: Ohne
  WLAN meldet sich das Board alle 20 Sekunden neu an, nach 3 Minuten ohne Hub baut es
  das WLAN neu auf, nach 10 Minuten startet es neu. Hängt die Firmware 90 Sekunden,
  startet ein Watchdog das Board neu.
- Nachtruhe: In der Zeit, die in der App eingestellt ist, standardmäßig 22 bis 7 Uhr,
  bleibt das Display dunkel. Der erste Tipp weckt es für 10 Sekunden, erst der zweite
  fragt an. Während einer Anfrage bleibt es an.
- Gegen Einbrennen wandert der Inhalt alle 2 Minuten um 4 Pixel.
- Für den Betrieb an einer Powerbank zieht das Board alle 7 Sekunden für 2 Sekunden
  mehr Strom, damit sie nicht abschaltet. Unsichtbar, auch nachts.
- Protokoll: Das Board schreibt Neustarts mit Grund (Strom an, Absturz, Unterspannung,
  Watchdog), Abbrüche von WLAN und Hub, Updates und alle 10 Minuten einen kurzen
  Lagebericht (Laufzeit, WLAN-Signal, freier Speicher, Pulse). Der Hub ergänzt, wann
  das Display verbunden und getrennt war. Die App zeigt die letzten 300 Einträge unter
  Einstellungen, "Protokoll". Ohne Verbindung sammelt das Board bis zu 40 Einträge und
  schickt sie nach.

  Schaltet die Powerbank ab? Dann zeigt das Protokoll eine Lücke: "Display getrennt",
  später "Start ... Grund: Strom eingeschaltet".
- Party-Modus (App, Einstellungen): Zwei tanzende Figuren in wechselnden Farben
  ersetzen den Status, dazu Discokugel, Luftschlangen, Luftballons und fallendes
  Konfetti. Jeder darf rein, ein Tipp fragt also nicht an, und auch während
  der Nachtruhe bleibt das Display an.
- Am Akku (USB abgezogen, Stromausfall) bleibt das Display auch tagsüber dunkel, ein
  Tipp weckt es für 10 Sekunden. Das WLAN spart Strom, Powerbank-Puls und Updates
  pausieren. Die App zeigt den Ladestand. Unter 20 % schickt der Hub eine
  Push-Mitteilung, einmal, bis das Board wieder am Netz oder über 30 % ist. Zurück am
  USB läuft alles wie vorher, und der Akku lädt.
- Bietet der Hub eine neue Firmware an, lädt das Display sie, sobald keine Anfrage
  läuft, und startet neu. Am Tag zeigt es dabei "Update" mit Fortschritt, nachts
  bleibt es dunkel. Erreicht die neue Firmware den Hub nicht binnen 5 Minuten, kehrt
  das Board zur alten zurück. Nach drei Fehlschlägen lässt es diese Version aus.

### Laufzeit am Akku

Mit WLAN nennt der Hersteller 90 bis über 230 mA. Stromsparen und dunkles Display
senken das, wie weit, zeigt erst eine Messung. Grob geschätzt hält ein Akku mit
1000 mAh einige Stunden bis etwa einen Tag. Der Akku ist ein Puffer für Stromausfall
und Umstecken, kein Ersatz für das Netzteil.

USB erkennt das Board an der Spannung an GPIO4: mit USB sollten es etwa 5 V sein, am
Akku höchstens 4,2 V. Ohne angeschlossenen Akku klappt das nicht: An einer Powerbank
hielt sich das Board für akkubetrieben und wurde dunkel. Der Akkubetrieb ist deshalb
standardmäßig aus. Einschalten: in `firmware/platformio.ini` bei `build_flags`
`-DTUERAMPEL_MIT_AKKU` ergänzen und einchecken. Vorher mit angeschlossenem Akku die
Erkennung prüfen: Der serielle Monitor zeigt die gemessene Spannung in Zeilen mit
"[strom]".

## Sprachen

App und Display können Deutsch und Englisch.

- **App:** Beim ersten Öffnen gilt die Sprache des Geräts, sonst Englisch. Umstellen
  unter Einstellungen, "Sprache der App". Die Wahl gilt je Gerät, auch für die
  Push-Mitteilungen.
- **Display:** Unter Einstellungen, "Sprache am Display". Der Hub gibt sie ans Display
  weiter, das Board merkt sie sich.

**Neue Sprache in der App:** In `hub/public/sprachen` die Datei `de.json` kopieren,
etwa als `fr.json`, alle Texte übersetzen und die Sprache in `index.json` eintragen.
`{name}` sind Platzhalter und bleiben stehen. Texte mit `_one` und `_other` sind Einzahl
und Mehrzahl. `npm test` im Ordner `hub` prüft, dass nichts fehlt.

**Neue Sprache am Display:** In `firmware/src/texts.cpp` eine Tabelle wie `EN` anlegen
und in `LANGUAGES` eintragen, in `hub/public/app.js` das Kürzel in `DISPLAY_SPRACHEN`
ergänzen. Die Schriften enthalten nur ASCII und deutsche Umlaute. Für Zeichen wie é
oder ñ müssen sie mit `firmware/tools/make_fonts.sh` neu erzeugt werden.

## Wenn etwas nicht klappt

- **Upload findet das Board nicht:** BOOT-Taster gedrückt halten, USB-Kabel
  einstecken, Taster loslassen, Upload wiederholen. Danach das Board einmal neu
  einstecken.
- **Bild steht auf dem Kopf:** In `firmware/include/config.h` den Wert
  `DISPLAY_ROTATION` von 1 auf 3 ändern und neu aufspielen.
- **Display bleibt schwarz:** Den seriellen Monitor in PlatformIO öffnen. Steht dort
  "Display nicht erkannt", hat die Firmware das Board nicht als 1,91-Zoll-Touch-Modell
  erkannt.
- **Zu hell oder zu dunkel:** `DISPLAY_BRIGHTNESS` in derselben Datei, 0 bis 255.
- **Bleibt bei "Verbinde mit dem WLAN":** WLAN-Name und Passwort in `secrets.h`
  prüfen. Der ESP32 kann nur 2,4 GHz, kein 5-GHz-WLAN.
- **Bleibt bei "Verbinde mit dem Hub":** Meist stimmt der Display-Schlüssel nicht.
  Der serielle Monitor zeigt dann wiederholt "[hub] getrennt".
- **Fehler beim Bauen "secrets.h fehlt":** Schritt 3 unter "Firmware aufspielen".
- **Powerbank schaltet trotzdem ab:** In `config.h` `KEEPALIVE_INTERVAL_MS` verkleinern
  oder `KEEPALIVE_PULSE_MS` vergrößern, höchstens 3000. Manche Powerbanks verlangen mehr
  Strom, als das Board ohne Display ziehen kann, dann hilft nur ein Netzteil.
- **Zeigt "WLAN-Daten fehlen":** Das Board hat noch nie eine Firmware mit `secrets.h`
  bekommen. Einmal per Kabel aufspielen.
- **Neues WLAN oder neuer Schlüssel:** `secrets.h` anpassen und einmal per Kabel
  aufspielen, das Board überschreibt dann die gespeicherten Werte.
- **Ladestand wirkt falsch:** Er kommt aus der Spannung und sinkt unter Last. Der
  serielle Monitor zeigt die gemessene Spannung in Zeilen mit "[strom]". Die Kurve
  steht in `firmware/src/power.cpp`, die USB-Schwelle `USB_DETECT_MV` in `config.h`.
- **Board startet neu oder ist immer wieder offline:** In der App unter Einstellungen,
  "Protokoll" nachsehen. Dort steht der Grund jedes Starts: "Strom eingeschaltet"
  heißt, der Strom war weg, etwa weil die Powerbank abgeschaltet hat. "Unterspannung"
  heißt, die Versorgung ist zu schwach.
- **Update kommt nicht an:** In der App unter Einstellungen zeigt "Firmware", welche
  Version läuft und welche der Hub anbietet. Der serielle Monitor zeigt Zeilen mit
  "[ota]".

## Aufbau des Repositories

```
firmware/
  platformio.ini        Build-Konfiguration
  boards/               Board-Definition des Herstellers
  include/config.h      Einstellungen: Ausrichtung, Helligkeit, Hub, Fristen
  include/secrets.example.h  Vorlage für WLAN und Display-Schlüssel
  include/lv_conf.h     LVGL-Konfiguration
  src/main.cpp          Start, BOOT-Taster
  src/controller.cpp    Ablauf: Status, Anfrage, Antwort, Offline, Nacht, Update
  src/hub_client.cpp    WLAN und WebSocket zum Hub
  src/credentials.cpp   WLAN und Schlüssel im Flash des Boards
  src/ota.cpp           Update über WLAN mit Rückfall auf die alte Firmware
  src/panel.cpp         Display an, aus, Helligkeit
  src/keepalive.cpp     Strompuls, der eine Powerbank wach hält
  src/logbook.cpp       Protokoll-Einträge, gehen an den Hub
  src/party.cpp         Party-Screen: Tänzer, Discokugel, Luftschlangen, Ballons, Konfetti
  src/power.cpp         Stromversorgung: Netzteil oder Akku, Ladestand
  src/texts.cpp         Texte am Display, je Sprache
  src/ui.cpp, ui.h      Die Screens
  src/fonts/            Erzeugte Schriften und Icons
  lib/LilyGo_AMOLED/    Display- und Touch-Treiber des Herstellers
  tools/make_fonts.sh   Erzeugt die Schriften neu
  tools/version.py      Setzt die Firmware-Version aus git
hub/
  src/index.ts          Worker: Adressen, Schlüsselprüfung, Testseite
  src/door.ts           Durable Object: Zustand, Fristen, Verteilung
  src/protocol.ts       Nachrichten und ihre Prüfung
  src/nacht.ts          Nachtruhe: Tag oder Nacht, nächster Wechsel
  src/webpush.ts        Push-Mitteilungen
  public/               Die App: HTML, JavaScript, CSS, Icons
  public/sprachen/      Texte der App, je Sprache
  test/                 Sprachen, Push, Nachtruhe, Ablauftest, Prüfung nach dem Ausrollen
  README.md             Einrichtung bei Cloudflare, englisch (README.de.md deutsch)
.github/workflows/      Tests, Firmware bauen, Hub mit Firmware ausrollen
docs/protocol.md        Nachrichten zwischen Display, Hub und App (protocol.de.md deutsch)
docs/                   Bilder
```

Die App liegt in `hub/public`, der Hub liefert sie aus.

## Verwendete Software

| Teil | Lizenz |
| --- | --- |
| [LVGL](https://github.com/lvgl/lvgl) 9.6.0 | MIT |
| [LilyGo-AMOLED-Series](https://github.com/Xinyuan-LilyGO/LilyGo-AMOLED-Series), Kopie in `firmware/lib` | MIT |
| [SensorLib](https://github.com/lewisxhe/SensorLib) 0.5.1 | MIT |
| [arduinoWebSockets](https://github.com/links2004/arduinoWebSockets) 2.7.2 | LGPL 2.1 |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) 7.4.3 | MIT |
| Schrift [Space Grotesk](https://github.com/floriankarsten/space-grotesk) | SIL Open Font License 1.1 |
| Schrift [Inter](https://github.com/rsms/inter) | SIL Open Font License 1.1 |
| [Tabler Icons](https://github.com/tabler/tabler-icons) | MIT |
| [Wrangler](https://github.com/cloudflare/workers-sdk) 4.162.0, nur zum Bauen | MIT oder Apache 2.0 |
| [http_ece](https://github.com/martinthomson/encrypted-content-encoding) 1.2.1, nur im Test | MIT |
