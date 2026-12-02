#pragma once

#include <stdint.h>

// Einstellungen, die man beim Aufbau an der Tuer anpassen will.
// Geheime Werte (WLAN, Schluessel) stehen in secrets.h.
namespace config {

// ---------- Display ----------

// Hochformat: 1 oder 3. Steht das Bild auf dem Kopf, den anderen Wert nehmen.
constexpr uint8_t DISPLAY_ROTATION = 1;

// Helligkeit von 0 bis 255. Mehr laesst das AMOLED schneller altern.
constexpr uint8_t DISPLAY_BRIGHTNESS = 200;

// Taster auf der Platine (BOOT). Wirkt wie ein Tipp auf das Display.
constexpr uint8_t BUTTON_PIN = 0;

// ---------- Hub ----------

constexpr const char *HUB_HOST = "tuerampel-hub.chris-otto.workers.dev";
constexpr uint16_t HUB_PORT = 443;

// Lebenszeichen an den Hub. Bleibt die Antwort so lange aus, baut das Display
// die Verbindung neu auf.
constexpr uint32_t PING_INTERVAL_MS = 30000;
constexpr uint32_t LINK_TIMEOUT_MS = 75000;

// Wartezeit zwischen zwei Verbindungsversuchen.
constexpr uint32_t RECONNECT_INTERVAL_MS = 5000;

// ---------- Ablauf ----------

// Wie lange eine Anfrage auf Antwort wartet. Muss zu ANFRAGE_FRIST_S im Hub passen.
constexpr uint32_t REQUEST_TIMEOUT_MS = 30000;

// Bestaetigt der Hub eine Anfrage nicht in dieser Zeit, kehrt das Display zurueck.
constexpr uint32_t REQUEST_ACK_TIMEOUT_MS = 5000;

// Wie lange "Herein!", "Jetzt nicht" oder "Keine Antwort" stehen bleiben.
constexpr uint32_t ANSWER_SHOW_MS = 6000;

// ---------- Wiederverbinden ----------

// Ohne WLAN in diesem Takt selbst neu anmelden. Das eingebaute automatische
// Wiederverbinden gibt auf, wenn der Router eine Weile weg war.
constexpr uint32_t WIFI_RETRY_MS = 20000;
// Ohne Hub so lange: WLAN ganz neu aufbauen
constexpr uint32_t WIFI_RESET_AFTER_MS = 3UL * 60 * 1000;
// Ohne Hub so lange: Board neu starten, als letzter Ausweg
constexpr uint32_t RESTART_AFTER_MS = 10UL * 60 * 1000;
// Haengt loop() laenger, startet der Watchdog das Board neu
constexpr uint32_t LOOP_WATCHDOG_MS = 90000;

// ---------- Dauerbetrieb ----------

// Nachtruhe: So lange bleibt das Display nach einem Tipp hell. Die Zeiten
// stellt man in der App ein.
constexpr uint32_t WAKE_MS = 10000;

// Gegen Einbrennen wandert der Inhalt in diesem Takt um einige Pixel.
constexpr uint32_t PIXEL_SHIFT_INTERVAL_MS = 120000;
constexpr int32_t PIXEL_SHIFT_PX = 4;

// Update ueber WLAN: nach einem Fehlschlag erst nach dieser Zeit neu versuchen.
constexpr uint32_t OTA_RETRY_MS = 30UL * 60 * 1000;

// Erreicht eine neue Firmware den Hub nicht in dieser Zeit, kehrt das Board
// zur alten zurueck. Nach drei Fehlschlaegen laesst es diese Version aus.
constexpr uint32_t OTA_VERIFY_TIMEOUT_MS = 5UL * 60 * 1000;
constexpr uint8_t OTA_MAX_FAILURES = 3;

// ---------- Akku ----------

// Haengt ein Akku direkt am Board (JST-Stecker)? Ohne Akku laesst sich USB nicht
// verlaesslich von Akku unterscheiden: an einer Powerbank hielt das Board sich
// faelschlich fuer akkubetrieben. Deshalb aus, bis ein Akku eingebaut und die
// Erkennung damit geprueft ist. Einschalten: in platformio.ini bei build_flags
// -DTUERAMPEL_MIT_AKKU ergaenzen und einchecken.
#ifdef TUERAMPEL_MIT_AKKU
constexpr bool BATTERY_INSTALLED = true;
#else
constexpr bool BATTERY_INSTALLED = false;
#endif

// Ab dieser Spannung an GPIO4 (nach Teiler) haengt das Board am Netzteil. Mit
// USB liegen dort etwa 5 V an, ein voller Akku hat 4,2 V.
constexpr uint16_t USB_DETECT_MV = 4500;
constexpr uint32_t MEASURE_INTERVAL_MS = 5000;
// Am Akku: so oft hoechstens den Ladestand an den Hub melden
constexpr uint32_t BATTERY_REPORT_MS = 60000;

// ---------- Powerbank ----------

// Viele Powerbanks schalten ab, wenn wenig Strom fliesst. Das Board zieht
// deshalb in diesem Takt kurz mehr Strom. Am Netzteil unnoetig: false.
// Am eigenen Akku des Boards setzt der Puls von selbst aus.
constexpr bool KEEPALIVE_ENABLED = true;
// Schaltet die Powerbank trotzdem ab: Takt verkuerzen oder Puls verlaengern.
// Viele Powerbanks pruefen den Strom ueber einige Sekunden gemittelt, deshalb
// ein Puls von 2 s alle 7 s statt 1 s alle 10 s.
constexpr uint32_t KEEPALIVE_INTERVAL_MS = 7000;
constexpr uint32_t KEEPALIVE_PULSE_MS = 2000;

// ---------- Logbuch ----------

// So oft schreibt das Board einen Lagebericht ins Logbuch.
constexpr uint32_t LOG_REPORT_INTERVAL_MS = 10UL * 60 * 1000;

}  // namespace config
