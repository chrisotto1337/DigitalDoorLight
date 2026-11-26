#pragma once

#include <cstdint>

// Stromversorgung: Netzteil oder Akku, und wie voll der Akku ist.
//
// Das Board hat keinen eigenen Baustein dafuer. Gemessen wird die Spannung an
// GPIO4 hinter einem Teiler 1:2. Steckt USB, liegen dort etwa 5 V an, am Akku
// hoechstens 4,2 V. Den Ladestand des Akkus kann das Board nur ohne USB messen.
namespace power {

enum class Source : uint8_t { Usb, Battery };

void begin();

// Alle MEASURE_INTERVAL_MS eine Messung. true, wenn sich Quelle oder
// gemeldeter Ladestand geaendert haben.
bool loop();

Source source();
bool onBattery();

// 0 bis 100, -1 am Netzteil oder vor der ersten Messung
int8_t percent();

// Letzte geglaettete Messung in Millivolt, fuer die Fehlersuche
uint16_t millivolts();

// Reine Rechnung, damit sie sich am Rechner testen laesst
int8_t percentFromMillivolts(uint16_t mv);

}  // namespace power
