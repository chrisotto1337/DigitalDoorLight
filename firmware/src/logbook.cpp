#include "logbook.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_system.h>
#include <stdarg.h>

#include "config.h"
#include "hub_client.h"
#include "keepalive.h"

namespace logbook {

namespace {

constexpr uint8_t CAPACITY = 40;
constexpr uint8_t TEXT_LENGTH = 120;
constexpr uint8_t PER_MESSAGE = 6;

struct Entry {
    uint32_t uptimeS;
    Level level;
    char text[TEXT_LENGTH];
};

Entry entries[CAPACITY];
uint8_t first = 0;   // aeltester Eintrag
uint8_t count = 0;
uint16_t dropped = 0;  // verloren, weil der Speicher voll war
uint32_t lastReportMs = 0;

const char *levelName(Level level) {
    switch (level) {
        case Level::Warning:
            return "warnung";
        case Level::Error:
            return "fehler";
        default:
            return "info";
    }
}

const char *resetReason() {
    switch (esp_reset_reason()) {
        case ESP_RST_POWERON:
            return "Strom eingeschaltet";
        case ESP_RST_EXT:
            return "Reset-Taste";
        case ESP_RST_SW:
            return "Neustart durch die Firmware";
        case ESP_RST_PANIC:
            return "Absturz";
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
            return "Watchdog, Firmware hing";
        case ESP_RST_DEEPSLEEP:
            return "Aufwachen aus dem Tiefschlaf";
        case ESP_RST_BROWNOUT:
            return "Unterspannung, Strom zu schwach";
        case ESP_RST_USB:
            return "USB";
        default:
            return "unbekannt";
    }
}

}  // namespace

void formatDuration(uint32_t seconds, char *buffer, uint8_t size) {
    const uint32_t minutes = seconds / 60;
    if (minutes < 60) {
        snprintf(buffer, size, "%lu min", static_cast<unsigned long>(minutes));
    } else if (minutes < 48 * 60) {
        snprintf(buffer, size, "%lu h %02lu min", static_cast<unsigned long>(minutes / 60),
                 static_cast<unsigned long>(minutes % 60));
    } else {
        snprintf(buffer, size, "%lu Tage %lu h", static_cast<unsigned long>(minutes / 1440),
                 static_cast<unsigned long>((minutes % 1440) / 60));
    }
}

void add(Level level, const char *format, ...) {
    Entry *entry;
    if (count < CAPACITY) {
        entry = &entries[(first + count) % CAPACITY];
        count++;
    } else {
        // Voll: den aeltesten ueberschreiben
        entry = &entries[first];
        first = (first + 1) % CAPACITY;
        dropped++;
    }
    entry->uptimeS = millis() / 1000;
    entry->level = level;
    va_list args;
    va_start(args, format);
    vsnprintf(entry->text, TEXT_LENGTH, format, args);
    va_end(args);
    Serial.printf("[log] %s: %s\n", levelName(level), entry->text);
}

void flush() {
    if (count == 0 || !hub::connected()) {
        return;
    }
    if (dropped > 0) {
        const uint16_t lost = dropped;
        dropped = 0;
        add(Level::Warning, "%u ältere Einträge verloren, Speicher war voll", lost);
    }
    JsonDocument message;
    message["typ"] = "log";
    message["jetzt_s"] = millis() / 1000;
    JsonArray list = message["eintraege"].to<JsonArray>();
    const uint8_t n = count < PER_MESSAGE ? count : PER_MESSAGE;
    for (uint8_t i = 0; i < n; i++) {
        const Entry &e = entries[(first + i) % CAPACITY];
        JsonObject o = list.add<JsonObject>();
        o["uptime_s"] = e.uptimeS;
        o["stufe"] = levelName(e.level);
        o["text"] = e.text;
    }
    if (hub::send(message)) {
        first = (first + n) % CAPACITY;
        count -= n;
    }
}

void noteRestart(const char *format, ...) {
    char text[TEXT_LENGTH];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    Preferences prefs;
    prefs.begin("logbuch", false);
    prefs.putString("neustart", text);
    prefs.end();
}

void logBoot(const char *firmwareVersion) {
    Preferences prefs;
    prefs.begin("logbuch", false);
    const uint32_t boots = prefs.getULong("starts", 0) + 1;
    prefs.putULong("starts", boots);
    const String planned = prefs.getString("neustart", "");
    if (planned.length() > 0) {
        prefs.remove("neustart");
    }
    prefs.end();
    if (planned.length() > 0) {
        add(Level::Warning, "%s", planned.c_str());
    }

    const esp_reset_reason_t reason = esp_reset_reason();
    const Level level = reason == ESP_RST_PANIC || reason == ESP_RST_BROWNOUT ||
                                reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT ||
                                reason == ESP_RST_WDT
                            ? Level::Error
                        : reason == ESP_RST_POWERON ? Level::Warning
                                                     : Level::Info;
    add(level, "Start Nr. %lu, Firmware %s, Grund: %s", static_cast<unsigned long>(boots),
        firmwareVersion, resetReason());
    lastReportMs = millis();
}

void loop() {
    if (millis() - lastReportMs < config::LOG_REPORT_INTERVAL_MS) {
        return;
    }
    lastReportMs = millis();
    char uptime[24];
    formatDuration(millis() / 1000, uptime, sizeof(uptime));
    add(Level::Info, "Läuft seit %s, WLAN %d dBm, freier Speicher %lu KB, Pulse %lu", uptime,
        WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0,
        static_cast<unsigned long>(ESP.getFreeHeap() / 1024),
        static_cast<unsigned long>(keepalive::pulses()));
}

}  // namespace logbook
