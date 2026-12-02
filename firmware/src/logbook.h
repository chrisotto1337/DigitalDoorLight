#pragma once

#include <cstdint>

// Logbuch: wichtige Ereignisse auf dem Board, etwa Neustarts mit Grund,
// WLAN- und Hub-Abbrueche, Updates und alle 10 Minuten ein Lagebericht. Die
// Eintraege gehen an den Hub, die App zeigt sie unter Einstellungen, Protokoll.
// Ohne Verbindung sammelt das Board bis zu 40 Eintraege und schickt sie nach.
//
// Nur aus loop() aufrufen, nicht aus anderen Tasks.
namespace logbook {

enum class Level : uint8_t { Info, Warning, Error };

void add(Level level, const char *format, ...) __attribute__((format(printf, 2, 3)));

// Schickt gesammelte Eintraege an den Hub, wenn verbunden. Aus loop() aufrufen.
void flush();

// Beim Start: Grund des letzten Neustarts und Zaehler, schreibt den ersten Eintrag.
void logBoot(const char *firmwareVersion);

// Vor einem gewollten Neustart: Grund im Flash merken, der naechste Start
// schreibt ihn ins Logbuch.
void noteRestart(const char *format, ...) __attribute__((format(printf, 1, 2)));

// Alle 10 Minuten ein Lagebericht. Aus loop() aufrufen.
void loop();

// Text fuer eine Dauer in Sekunden, etwa "2 h 05 min". Fuer Eintraege.
void formatDuration(uint32_t seconds, char *buffer, uint8_t size);

}  // namespace logbook
