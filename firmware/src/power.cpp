#include "power.h"

#include <Arduino.h>

#include "config.h"
#include "logbook.h"

namespace power {

namespace {

constexpr uint8_t ADC_PIN = 4;
constexpr uint8_t SAMPLES = 8;

// Entladekurve eines LiPo-Akkus unter leichter Last, Millivolt zu Prozent
struct Point {
    uint16_t mv;
    int8_t percent;
};
constexpr Point CURVE[] = {
    {4150, 100}, {4050, 90}, {3970, 80}, {3900, 70}, {3840, 60}, {3790, 50},
    {3750, 40},  {3710, 30}, {3670, 20}, {3620, 10}, {3500, 5},  {3300, 0},
};
constexpr uint8_t CURVE_POINTS = sizeof(CURVE) / sizeof(CURVE[0]);

Source current = Source::Usb;
bool measured = false;
uint32_t lastMeasureMs = 0;
float smoothed = 0;           // geglaettete Spannung am Akku
int8_t reported = -1;         // zuletzt gemeldeter Ladestand
uint8_t sourceVotes = 0;      // aufeinanderfolgende Messungen fuer einen Wechsel

uint16_t read() {
    uint32_t sum = 0;
    for (uint8_t i = 0; i < SAMPLES; i++) {
        sum += analogReadMilliVolts(ADC_PIN);
    }
    // Spannungsteiler 1:2 auf der Platine
    return static_cast<uint16_t>(sum * 2 / SAMPLES);
}

}  // namespace

int8_t percentFromMillivolts(uint16_t mv) {
    if (mv >= CURVE[0].mv) {
        return 100;
    }
    for (uint8_t i = 1; i < CURVE_POINTS; i++) {
        if (mv >= CURVE[i].mv) {
            const Point &hi = CURVE[i - 1];
            const Point &lo = CURVE[i];
            return static_cast<int8_t>(lo.percent + (static_cast<int32_t>(mv - lo.mv) *
                                                     (hi.percent - lo.percent)) /
                                                        (hi.mv - lo.mv));
        }
    }
    return 0;
}

void begin() {
    analogSetPinAttenuation(ADC_PIN, ADC_11db);
    const uint16_t mv = read();
    if (!config::BATTERY_INSTALLED) {
        // Ohne Akku gilt immer Netzteil. Die Spannung nur zur Fehlersuche ausgeben.
        Serial.printf("[strom] ohne Akku eingestellt, GPIO4 misst %u mV\n", mv);
        return;
    }
    current = mv >= config::USB_DETECT_MV ? Source::Usb : Source::Battery;
    smoothed = mv;
    measured = true;
    lastMeasureMs = millis();
    if (current == Source::Battery) {
        reported = percentFromMillivolts(mv);
    }
    Serial.printf("[strom] %s, %u mV\n", current == Source::Usb ? "Netzteil" : "Akku", mv);
}

bool loop() {
    if (!config::BATTERY_INSTALLED) {
        return false;
    }
    const uint32_t now = millis();
    if (now - lastMeasureMs < config::MEASURE_INTERVAL_MS) {
        return false;
    }
    lastMeasureMs = now;
    const uint16_t mv = read();

    // Wechsel erst nach zwei Messungen in Folge, mit Abstand zwischen den Schwellen
    const bool looksUsb = current == Source::Usb ? mv >= config::USB_DETECT_MV - 200
                                                 : mv >= config::USB_DETECT_MV;
    const Source seen = looksUsb ? Source::Usb : Source::Battery;
    if (seen != current) {
        if (++sourceVotes >= 2) {
            sourceVotes = 0;
            current = seen;
            smoothed = mv;
            reported = current == Source::Battery ? percentFromMillivolts(mv) : -1;
            Serial.printf("[strom] jetzt %s, %u mV\n", current == Source::Usb ? "Netzteil" : "Akku",
                          mv);
            logbook::add(logbook::Level::Warning, "Strom jetzt %s, %u mV",
                         current == Source::Usb ? "Netzteil" : "Akku", mv);
            return true;
        }
        return false;
    }
    sourceVotes = 0;

    if (current == Source::Usb) {
        smoothed = mv;
        return false;
    }

    // Die Spannung schwankt mit der Last (WLAN, Display). Langsam nachfuehren.
    smoothed += (mv - smoothed) * 0.2f;
    const int8_t now_percent = percentFromMillivolts(static_cast<uint16_t>(smoothed));
    // Nur deutliche Aenderungen melden, und am Akku nie nach oben springen
    if (reported < 0 || now_percent <= reported - 2) {
        reported = now_percent;
        return true;
    }
    return false;
}

Source source() {
    return current;
}

bool onBattery() {
    return measured && current == Source::Battery;
}

int8_t percent() {
    return onBattery() ? reported : -1;
}

uint16_t millivolts() {
    return static_cast<uint16_t>(smoothed);
}

}  // namespace power
