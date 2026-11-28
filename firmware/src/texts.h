#pragma once

#include <cstdint>

// Texte auf dem Display, je Sprache. Die Sprache stellt man in der App ein,
// das Board merkt sie sich fuer den naechsten Start.
//
// Neue Sprache: in texts.cpp eine Tabelle wie EN anlegen und in LANGUAGES
// eintragen, in der App DISPLAY_SPRACHEN ergaenzen. Die Schriften enthalten nur
// ASCII und deutsche Umlaute, andere Zeichen brauchen neue Schriften
// (tools/make_fonts.sh).
namespace texts {

enum class Id : uint8_t {
    None,  // kein Text
    ConnectingTitle,
    ConnectingWifi,
    ConnectingHub,
    MissingCredentials,
    FreeTitle,
    FreeSubtitle,
    AskTitle,
    AskSubtitle,
    BusyTitle,
    BusySubtitle,
    TapToAsk,
    OfflineKnock,
    RequestingTitle,
    RequestingSubtitle,
    Cancel,
    SecondsOne,    // printf-Format mit %lu
    SecondsOther,  // printf-Format mit %lu
    GrantedTitle,
    GrantedSubtitle,
    DeniedTitle,
    DeniedSubtitle,
    NoAnswerTitle,
    NoAnswerSubtitle,
    UpdateTitle,
    UpdateSubtitle,
    PartyTitle,
    PartySubtitle,
    Count,
};

// Liest die gespeicherte Sprache. Vor dem ersten Screen aufrufen.
void begin();

// Neue Sprache vom Hub. Unbekannte Kuerzel ergeben Englisch.
// true, wenn sich etwas geaendert hat.
bool setLanguage(const char *code);

const char *language();
const char *get(Id id);

}  // namespace texts
