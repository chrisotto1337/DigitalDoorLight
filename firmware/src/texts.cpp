#include "texts.h"

#include <Arduino.h>
#include <Preferences.h>

namespace texts {

namespace {

constexpr uint8_t COUNT = static_cast<uint8_t>(Id::Count);
using Table = const char *const[COUNT];

// Reihenfolge wie in texts::Id. \n bricht in Titeln die Zeile.
Table DE = {
    "",
    "Verbinde",
    "mit dem WLAN",
    "mit dem Hub",
    "WLAN-Daten fehlen",
    "Frei",
    "Komm rein",
    "Bitte\nfragen",
    "Bin beschäftigt",
    "Nicht\nstören",
    "Im Termin",
    "Zum Anfragen tippen",
    "Offline, bitte klopfen",
    "Anfrage\nläuft",
    "Warte auf Antwort",
    "Abbrechen",
    "noch %lu Sekunde",
    "noch %lu Sekunden",
    "Herein!",
    "Du darfst rein",
    "Jetzt\nnicht",
    "Später nochmal",
    "Keine\nAntwort",
    "Bitte klopfen",
    "Update",
    "Gleich wieder da",
    "Party!",
    "Einfach reinkommen",
};

Table EN = {
    "",
    "One\nmoment",
    "connecting to Wi-Fi",
    "connecting to the hub",
    "Wi-Fi details missing",
    "Free",
    "Come in",
    "Please\nask",
    "I'm busy",
    "Do not\ndisturb",
    "In a meeting",
    "Tap to ask",
    "Offline, please knock",
    "Request\nsent",
    "Waiting for answer",
    "Cancel",
    "%lu second left",
    "%lu seconds left",
    "Come in!",
    "You may enter",
    "Not\nnow",
    "Try again later",
    "No\nanswer",
    "Please knock",
    "Update",
    "Back in a moment",
    "Party!",
    "Just come in",
};

struct Language {
    const char *code;
    const char *const *table;
};

constexpr Language LANGUAGES[] = {
    {"de", DE},
    {"en", EN},
};
constexpr uint8_t LANGUAGE_COUNT = sizeof(LANGUAGES) / sizeof(LANGUAGES[0]);
// Fuer unbekannte Kuerzel
constexpr uint8_t FALLBACK = 1;
static_assert(LANGUAGES[FALLBACK].table == EN, "Rueckfall ist Englisch");

constexpr const char *STORE = "anzeige";
uint8_t current = 0;  // Deutsch bis zur ersten Nachricht vom Hub

uint8_t find(const char *code) {
    for (uint8_t i = 0; i < LANGUAGE_COUNT; i++) {
        if (strcmp(LANGUAGES[i].code, code) == 0) {
            return i;
        }
    }
    return FALLBACK;
}

}  // namespace

void begin() {
    Preferences prefs;
    prefs.begin(STORE, true);
    current = find(prefs.getString("sprache", "de").c_str());
    prefs.end();
}

bool setLanguage(const char *code) {
    const uint8_t next = find(code);
    if (next == current) {
        return false;
    }
    current = next;
    Preferences prefs;
    prefs.begin(STORE, false);
    prefs.putString("sprache", LANGUAGES[current].code);
    prefs.end();
    Serial.printf("[anzeige] Sprache %s\n", LANGUAGES[current].code);
    return true;
}

const char *language() {
    return LANGUAGES[current].code;
}

const char *get(Id id) {
    const uint8_t index = static_cast<uint8_t>(id);
    return index < COUNT ? LANGUAGES[current].table[index] : "";
}

}  // namespace texts
