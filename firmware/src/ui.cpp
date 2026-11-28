#include "ui.h"

#include <lvgl.h>

#include <initializer_list>

#include "party.h"
#include "fonts/fonts.h"
#include "texts.h"

namespace ui {

namespace {

// Farben aus dem Entwurf
constexpr uint32_t COLOR_BACKGROUND = 0x000000;
constexpr uint32_t COLOR_TEXT       = 0xFFFFFF;
constexpr uint32_t COLOR_TEXT_MUTED = 0xC9D1D9;
constexpr uint32_t COLOR_STATUS     = 0x8B96A3;
constexpr uint32_t COLOR_TRACK      = 0x2A3138;
constexpr uint32_t COLOR_GREEN      = 0x19A654;
constexpr uint32_t COLOR_YELLOW     = 0xF5B800;
constexpr uint32_t COLOR_RED        = 0xE5372C;
constexpr uint32_t COLOR_ON_GREEN   = 0x04210F;
constexpr uint32_t COLOR_ON_YELLOW  = 0x1F1600;
constexpr uint32_t COLOR_ON_RED     = 0xFFFFFF;
constexpr uint32_t COLOR_ON_STATUS  = 0x111417;

// Masse aus dem Entwurf (240 x 536)
constexpr int32_t PADDING       = 16;
constexpr int32_t STATUS_HEIGHT = 22;
constexpr int32_t FOOTER_HEIGHT = 72;
constexpr int32_t BAR_RANGE     = 1000;

struct ScreenSpec {
    const char *icon;
    bool onDisc;            // Icon auf farbiger Scheibe oder frei stehend
    int32_t discSize;
    uint32_t accent;        // Farbe der Scheibe bzw. des frei stehenden Icons
    uint32_t onAccent;      // Farbe des Icons auf der Scheibe
    texts::Id title;
    const lv_font_t *titleFont;
    int32_t titleLineSpace;
    texts::Id subtitle;
    texts::Id footer;       // Id::None: kein Feld unten
    uint32_t footerBorder;
    bool countdown;
};

constexpr uint8_t SCREEN_COUNT = 10;

using T = texts::Id;

// Reihenfolge wie in ui::Screen
const ScreenSpec SPECS[SCREEN_COUNT] = {
    // Connecting
    {ICON_WIFI, false, 0, COLOR_STATUS, 0,
     T::ConnectingTitle, &font_title_46, -12, T::ConnectingWifi, T::None, 0, false},
    // Free
    {ICON_CHECK, true, 184, COLOR_GREEN, COLOR_ON_GREEN,
     T::FreeTitle, &font_title_64, 0, T::FreeSubtitle, T::None, 0, false},
    // Ask
    {ICON_QUESTION, true, 176, COLOR_YELLOW, COLOR_ON_YELLOW,
     T::AskTitle, &font_title_46, -12, T::AskSubtitle,
     T::TapToAsk, COLOR_YELLOW, false},
    // Busy
    {ICON_MINUS, true, 176, COLOR_RED, COLOR_ON_RED,
     T::BusyTitle, &font_title_46, -12, T::BusySubtitle,
     T::TapToAsk, COLOR_RED, false},
    // Requesting
    {ICON_BELL, false, 0, COLOR_YELLOW, 0,
     T::RequestingTitle, &font_title_40, -10, T::RequestingSubtitle,
     T::Cancel, COLOR_STATUS, true},
    // Granted
    {ICON_DOOR, true, 184, COLOR_GREEN, COLOR_ON_GREEN,
     T::GrantedTitle, &font_title_46, 0, T::GrantedSubtitle, T::None, 0, false},
    // Denied
    {ICON_X, true, 176, COLOR_RED, COLOR_ON_RED,
     T::DeniedTitle, &font_title_46, -12, T::DeniedSubtitle, T::None, 0, false},
    // NoAnswer
    {ICON_CLOCK, true, 176, COLOR_STATUS, COLOR_ON_STATUS,
     T::NoAnswerTitle, &font_title_46, -12, T::NoAnswerSubtitle, T::None, 0, false},
    // Updating
    {ICON_DOWNLOAD, false, 0, COLOR_STATUS, 0,
     T::UpdateTitle, &font_title_46, 0, T::UpdateSubtitle, T::None, 0, true},
    // Party: statt Icon tanzen zwei Figuren, dazu Deko (party.cpp)
    {"", false, 0, COLOR_TEXT, 0,
     T::PartyTitle, &font_title_64, 0, T::PartySubtitle, T::None, 0, false},
};
static_assert(static_cast<uint8_t>(Screen::Party) + 1 == SCREEN_COUNT,
              "SPECS passt nicht zu ui::Screen");

lv_obj_t *statusIcon     = nullptr;
lv_obj_t *column         = nullptr;
lv_obj_t *disc           = nullptr;
lv_obj_t *discIcon       = nullptr;
lv_obj_t *plainIcon      = nullptr;
lv_obj_t *dancerBox      = nullptr;
lv_obj_t *title          = nullptr;
lv_obj_t *subtitle       = nullptr;
lv_obj_t *bar            = nullptr;
lv_obj_t *countdownLabel = nullptr;
lv_obj_t *footer         = nullptr;
lv_obj_t *footerLabel    = nullptr;

Screen currentScreen   = Screen::Connecting;
TapHandler tapHandler  = nullptr;
uint32_t shownSeconds  = UINT32_MAX;
uint32_t shownPercent  = UINT32_MAX;
texts::Id connectingDetail = texts::Id::ConnectingWifi;
bool isOnline = false;

// Ohne Hub kann das Display nicht anfragen, das Feld unten sagt es.
const char *footerText(Screen screen, const ScreenSpec &spec) {
    if (!isOnline && (screen == Screen::Ask || screen == Screen::Busy)) {
        return texts::get(texts::Id::OfflineKnock);
    }
    return texts::get(spec.footer);
}

// Ein reiner Layout-Behaelter: unsichtbar, nicht scrollbar, laesst Tipps durch.
lv_obj_t *makeBox(lv_obj_t *parent) {
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_clickable(box, false);
    lv_obj_set_scrollable(box, false);
    return box;
}

lv_obj_t *makeLabel(lv_obj_t *parent, const lv_font_t *font, uint32_t color) {
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
    return label;
}

void onScreenClicked(lv_event_t *) {
    if (tapHandler != nullptr) {
        tapHandler(Tap::Screen);
    }
}

void onFooterClicked(lv_event_t *) {
    if (tapHandler != nullptr) {
        tapHandler(Tap::Footer);
    }
}

}  // namespace

void init(TapHandler onTap) {
    tapHandler = onTap;

    lv_obj_t *root = lv_screen_active();
    lv_obj_set_style_bg_color(root, lv_color_hex(COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
    lv_obj_set_scrollable(root, false);
    // Das ganze Display ist die Tippflaeche.
    lv_obj_set_clickable(root, true);
    lv_obj_add_event_cb(root, onScreenClicked, LV_EVENT_CLICKED, nullptr);

    const int32_t width  = lv_display_get_horizontal_resolution(nullptr);
    const int32_t height = lv_display_get_vertical_resolution(nullptr);
    const int32_t contentWidth = width - 2 * PADDING;

    // Party-Deko zuerst, damit sie hinter allem anderen liegt
    party::createBackground(root);

    // Statuszeile oben rechts
    statusIcon = makeLabel(root, &font_icon_22, COLOR_STATUS);
    lv_label_set_text(statusIcon, ICON_WIFI);
    lv_obj_align(statusIcon, LV_ALIGN_TOP_RIGHT, -PADDING, PADDING);

    // Mittlerer Bereich: Icon, Ueberschrift, Unterzeile, Countdown
    column = makeBox(root);
    lv_obj_set_size(column, contentWidth,
                    height - 2 * PADDING - STATUS_HEIGHT - FOOTER_HEIGHT);
    lv_obj_align(column, LV_ALIGN_TOP_MID, 0, PADDING + STATUS_HEIGHT);
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(column, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(column, 16, 0);

    disc = makeBox(column);
    lv_obj_set_style_radius(disc, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(disc, LV_OPA_COVER, 0);
    discIcon = makeLabel(disc, &font_icon_104, COLOR_TEXT);
    lv_obj_center(discIcon);

    plainIcon = makeLabel(column, &font_icon_104, COLOR_TEXT);

    dancerBox = party::createDancers(column);

    title = makeLabel(column, &font_title_46, COLOR_TEXT);
    lv_obj_set_width(title, contentWidth);

    subtitle = makeLabel(column, &font_text_20, COLOR_TEXT_MUTED);
    lv_obj_set_width(subtitle, contentWidth);

    bar = lv_bar_create(column);
    lv_obj_set_clickable(bar, false);
    lv_obj_set_size(bar, contentWidth, 10);
    lv_bar_set_range(bar, 0, BAR_RANGE);
    lv_obj_set_style_radius(bar, 5, LV_PART_MAIN);
    lv_obj_set_style_bg_color(bar, lv_color_hex(COLOR_TRACK), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(bar, 5, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(bar, lv_color_hex(COLOR_YELLOW), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_margin_top(bar, 8, 0);

    countdownLabel = makeLabel(column, &font_text_17, COLOR_TEXT_MUTED);
    lv_obj_set_width(countdownLabel, contentWidth);
    lv_obj_set_style_margin_top(countdownLabel, -6, 0);

    // Feld unten: Hinweis auf den Tipp
    footer = makeBox(root);
    lv_obj_set_size(footer, contentWidth, FOOTER_HEIGHT);
    lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, -PADDING);
    lv_obj_set_style_radius(footer, 16, 0);
    lv_obj_set_style_border_width(footer, 2, 0);
    lv_obj_set_style_border_opa(footer, LV_OPA_COVER, 0);
    // Eigene Tippflaeche, damit "Abbrechen" nicht versehentlich ausgeloest wird.
    lv_obj_set_clickable(footer, true);
    lv_obj_set_style_bg_color(footer, lv_color_hex(COLOR_TEXT), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(footer, LV_OPA_20, LV_STATE_PRESSED);
    lv_obj_add_event_cb(footer, onFooterClicked, LV_EVENT_CLICKED, nullptr);
    footerLabel = makeLabel(footer, &font_text_17, COLOR_TEXT);
    lv_obj_center(footerLabel);

    setOnline(false);
    show(Screen::Connecting);
}

void show(Screen screen) {
    currentScreen = screen;
    const ScreenSpec &spec = SPECS[static_cast<uint8_t>(screen)];

    const bool isParty = screen == Screen::Party;
    party::setVisible(isParty);
    lv_obj_set_hidden(disc, !spec.onDisc);
    lv_obj_set_hidden(plainIcon, spec.onDisc || isParty);
    if (spec.onDisc) {
        lv_obj_set_size(disc, spec.discSize, spec.discSize);
        lv_obj_set_style_bg_color(disc, lv_color_hex(spec.accent), 0);
        lv_obj_set_style_text_color(discIcon, lv_color_hex(spec.onAccent), 0);
        lv_label_set_text(discIcon, spec.icon);
    } else {
        lv_obj_set_style_text_color(plainIcon, lv_color_hex(spec.accent), 0);
        lv_label_set_text(plainIcon, spec.icon);
    }

    lv_obj_set_style_text_font(title, spec.titleFont, 0);
    lv_obj_set_style_text_line_space(title, spec.titleLineSpace, 0);
    lv_label_set_text(title, texts::get(spec.title));
    lv_label_set_text(subtitle,
                      texts::get(screen == Screen::Connecting ? connectingDetail : spec.subtitle));

    lv_obj_set_hidden(bar, !spec.countdown);
    lv_obj_set_hidden(countdownLabel, !spec.countdown);
    if (spec.countdown) {
        shownSeconds = UINT32_MAX;
        shownPercent = UINT32_MAX;
        lv_bar_set_value(bar, BAR_RANGE, LV_ANIM_OFF);
        lv_label_set_text(countdownLabel, "");
    }

    lv_obj_set_hidden(footer, spec.footer == texts::Id::None);
    if (spec.footer != texts::Id::None) {
        lv_obj_set_style_border_color(footer, lv_color_hex(spec.footerBorder), 0);
        lv_label_set_text(footerLabel, footerText(screen, spec));
    }
}

Screen current() {
    return currentScreen;
}

void setCountdown(uint32_t remainingMs, uint32_t totalMs) {
    if (totalMs == 0) {
        return;
    }
    if (remainingMs > totalMs) {
        remainingMs = totalMs;
    }
    lv_bar_set_value(bar, static_cast<int32_t>(
                              static_cast<uint64_t>(remainingMs) * BAR_RANGE / totalMs),
                     LV_ANIM_OFF);

    const uint32_t seconds = (remainingMs + 999) / 1000;
    if (seconds != shownSeconds) {
        shownSeconds = seconds;
        lv_label_set_text_fmt(
            countdownLabel,
            texts::get(seconds == 1 ? texts::Id::SecondsOne : texts::Id::SecondsOther),
            static_cast<unsigned long>(seconds));
    }
}

bool setProgress(uint32_t done, uint32_t total) {
    const uint32_t percent =
        total == 0 ? 0 : static_cast<uint32_t>(static_cast<uint64_t>(done) * 100 / total);
    if (percent == shownPercent) {
        return false;
    }
    shownPercent = percent;
    lv_bar_set_value(bar, static_cast<int32_t>(percent * BAR_RANGE / 100), LV_ANIM_OFF);
    lv_label_set_text_fmt(countdownLabel, "%lu %%", static_cast<unsigned long>(percent));
    return true;
}

void setShift(int32_t dx, int32_t dy) {
    for (lv_obj_t *part : {statusIcon, column, footer}) {
        lv_obj_set_style_translate_x(part, dx, 0);
        lv_obj_set_style_translate_y(part, dy, 0);
    }
}

void setOnline(bool online) {
    isOnline = online;
    lv_label_set_text(statusIcon, online ? ICON_WIFI : ICON_WIFI_OFF);
    const ScreenSpec &spec = SPECS[static_cast<uint8_t>(currentScreen)];
    if (spec.footer != texts::Id::None) {
        lv_label_set_text(footerLabel, footerText(currentScreen, spec));
    }
}

void setConnectingDetail(texts::Id text) {
    connectingDetail = text;
    if (currentScreen == Screen::Connecting) {
        lv_label_set_text(subtitle, texts::get(text));
    }
}

void refreshTexts() {
    const ScreenSpec &spec = SPECS[static_cast<uint8_t>(currentScreen)];
    lv_label_set_text(title, texts::get(spec.title));
    lv_label_set_text(
        subtitle, texts::get(currentScreen == Screen::Connecting ? connectingDetail : spec.subtitle));
    if (spec.footer != texts::Id::None) {
        lv_label_set_text(footerLabel, footerText(currentScreen, spec));
    }
    // Countdown beim naechsten Takt in der neuen Sprache
    shownSeconds = UINT32_MAX;
}

}  // namespace ui
