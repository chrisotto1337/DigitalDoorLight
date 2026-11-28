#include "party.h"

#include <math.h>

#include <initializer_list>

namespace party {

namespace {

constexpr float PI_F = 3.14159265f;
constexpr uint32_t FRAME_MS = 80;  // gut 12 Bilder pro Sekunde

int32_t screenWidth = 240;
int32_t screenHeight = 536;

lv_obj_t *background = nullptr;
lv_obj_t *dancerBox = nullptr;
lv_timer_t *timer = nullptr;
float t = 0;

// Kleiner Zufallsgenerator, immer gleich ab Start
uint32_t seed = 12345;
uint32_t randomNumber() {
    seed = seed * 1664525UL + 1013904223UL;
    return seed >> 8;
}
int32_t randomBetween(int32_t low, int32_t high) {
    return low + static_cast<int32_t>(randomNumber() % static_cast<uint32_t>(high - low + 1));
}

lv_obj_t *makeShape(lv_obj_t *parent, int32_t w, int32_t h, int32_t radius) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_clickable(o, false);
    lv_obj_set_scrollable(o, false);
    return o;
}

lv_obj_t *makeLine(lv_obj_t *parent, int32_t width) {
    lv_obj_t *l = lv_line_create(parent);
    lv_obj_set_pos(l, 0, 0);
    lv_obj_set_clickable(l, false);
    lv_obj_set_style_line_width(l, width, 0);
    lv_obj_set_style_line_rounded(l, true, 0);
    return l;
}

lv_point_precise_t at(float x, float y) {
    return {static_cast<lv_value_precise_t>(x), static_cast<lv_value_precise_t>(y)};
}

constexpr uint32_t PARTY_COLORS[] = {0xFF4D6D, 0xFFC93C, 0x3DDC84, 0x4CC9F0, 0xB15EFF, 0xFF8C42};
constexpr uint8_t PARTY_COLOR_COUNT = sizeof(PARTY_COLORS) / sizeof(PARTY_COLORS[0]);

// ---------- Konfetti ----------

constexpr uint8_t CONFETTI_COUNT = 26;
struct Confetti {
    lv_obj_t *obj;
    float x, y, speed, drift, phase;
};
Confetti confetti[CONFETTI_COUNT];

void resetConfetti(Confetti &c, bool anywhere) {
    c.x = static_cast<float>(randomBetween(0, screenWidth - 6));
    c.y = anywhere ? static_cast<float>(randomBetween(-20, screenHeight)) : -10.0f;
    c.speed = 2.5f + static_cast<float>(randomBetween(0, 30)) / 10.0f;
    c.drift = 1.0f + static_cast<float>(randomBetween(0, 20)) / 10.0f;
    c.phase = static_cast<float>(randomBetween(0, 628)) / 100.0f;
}

void moveConfetti() {
    for (Confetti &c : confetti) {
        c.y += c.speed;
        if (c.y > screenHeight) {
            resetConfetti(c, false);
        }
        const float wobble = sinf(t * 1.5f + c.phase);
        // Drehen vortaeuschen: breit, dann hoch, wie ein flatterndes Papierstueck
        const bool flat = wobble > 0;
        lv_obj_set_size(c.obj, flat ? 7 : 3, flat ? 4 : 7);
        lv_obj_set_pos(c.obj, static_cast<int32_t>(c.x + wobble * c.drift * 4),
                       static_cast<int32_t>(c.y));
    }
}

// ---------- Luftschlangen ----------

constexpr uint8_t STREAMER_COUNT = 4;
constexpr uint8_t STREAMER_POINTS = 12;
struct Streamer {
    lv_obj_t *line;
    float startX, length, amplitude, phase;
    lv_point_precise_t points[STREAMER_POINTS];
};
Streamer streamers[STREAMER_COUNT];

void moveStreamers() {
    for (Streamer &s : streamers) {
        for (uint8_t i = 0; i < STREAMER_POINTS; i++) {
            const float f = static_cast<float>(i) / (STREAMER_POINTS - 1);
            // Oben fest, unten schwingt sie weiter aus
            const float swing = sinf(f * 3 * PI_F + t * 0.9f + s.phase) * s.amplitude * (0.3f + f);
            s.points[i] = at(s.startX + swing, f * s.length);
        }
        lv_line_set_points(s.line, s.points, STREAMER_POINTS);
    }
}

// ---------- Luftballons ----------

constexpr uint8_t BALLOON_COUNT = 3;
constexpr int32_t BALLOON_W = 30;
constexpr int32_t BALLOON_H = 38;
struct Balloon {
    lv_obj_t *body;
    lv_obj_t *shine;
    lv_obj_t *string;
    float x, y, phase;
    lv_point_precise_t points[4];
};
Balloon balloons[BALLOON_COUNT];

void moveBalloons() {
    for (Balloon &b : balloons) {
        const float bob = sinf(t * 0.6f + b.phase) * 6;
        const float sway = sinf(t * 0.4f + b.phase) * 3;
        const float x = b.x + sway;
        const float y = b.y + bob;
        lv_obj_set_pos(b.body, static_cast<int32_t>(x), static_cast<int32_t>(y));
        lv_obj_set_pos(b.shine, static_cast<int32_t>(x + 7), static_cast<int32_t>(y + 7));
        const float knotX = x + BALLOON_W / 2.0f;
        const float knotY = y + BALLOON_H;
        for (uint8_t i = 0; i < 4; i++) {
            b.points[i] = at(knotX + sinf(t + b.phase + i) * 3 * i, knotY + i * 14);
        }
        lv_line_set_points(b.string, b.points, 4);
    }
}

// ---------- Discokugel ----------

constexpr int32_t BALL_SIZE = 46;
constexpr int32_t FACET = 7;
constexpr uint8_t FACETS_PER_ROW = 7;
constexpr uint8_t SPARKLE_COUNT = 4;
lv_obj_t *ball = nullptr;
lv_obj_t *facets[FACETS_PER_ROW * FACETS_PER_ROW];
lv_obj_t *sparkles[SPARKLE_COUNT];
lv_obj_t *ballString = nullptr;
lv_point_precise_t ballStringPoints[2];

void moveDiscoBall() {
    // Die Facetten wandern seitlich durch Lichtwerte, das sieht nach Drehen aus
    for (uint8_t row = 0; row < FACETS_PER_ROW; row++) {
        for (uint8_t col = 0; col < FACETS_PER_ROW; col++) {
            const float wave = sinf(col * 0.9f - t * 2.2f + row * 0.4f);
            lv_color_t color;
            if (wave > 0.85f) {
                color = lv_color_hex(PARTY_COLORS[(row + col + static_cast<int>(t)) % PARTY_COLOR_COUNT]);
            } else {
                const uint8_t grey = static_cast<uint8_t>(120 + 100 * (wave + 1) / 2);
                color = lv_color_make(grey, grey, static_cast<uint8_t>(grey + 20 > 255 ? 255 : grey + 20));
            }
            lv_obj_set_style_bg_color(facets[row * FACETS_PER_ROW + col], color, 0);
        }
    }
    for (uint8_t i = 0; i < SPARKLE_COUNT; i++) {
        const float blink = sinf(t * 2.5f + i * 1.7f);
        lv_obj_set_style_bg_opa(sparkles[i], blink > 0.3f ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    }
}

// ---------- Tanzende Figuren ----------

constexpr int32_t DANCER_BOX_W = 208;
constexpr int32_t DANCER_BOX_H = 190;
constexpr int32_t LINE_WIDTH = 8;
constexpr int32_t HEAD_SIZE = 30;
constexpr float TORSO = 50;
constexpr float UPPER_ARM = 26;
constexpr float LOWER_ARM = 24;
constexpr float THIGH = 32;
constexpr float SHIN = 30;
constexpr float HIP_Y = 118;

struct Figure {
    float centerX;
    float phase;  // die zweite tanzt gegengleich
    lv_obj_t *head;
    lv_obj_t *lines[5];  // Rumpf, Arm links, Arm rechts, Bein links, Bein rechts
    lv_point_precise_t points[5][3];
};
Figure figures[2] = {{58, 0, nullptr, {}, {}}, {150, PI_F, nullptr, {}, {}}};

// Ein Gelenk: von start aus mit Laenge und Winkel (Grad, 0 = rechts, 90 = unten)
lv_point_precise_t limb(const lv_point_precise_t &start, float length, float degrees) {
    const float r = degrees * PI_F / 180.0f;
    return at(start.x + length * cosf(r), start.y + length * sinf(r));
}

void pose(Figure &f, uint16_t hue) {
    const float s = sinf(t + f.phase);
    const float c = cosf(t + f.phase);
    // Huepfen im doppelten Takt, Huefte schwingt seitlich
    const float bounce = -fabsf(sinf(2 * (t + f.phase))) * 10;
    const float sway = s * 8;

    const lv_point_precise_t hip = at(f.centerX + sway, HIP_Y + bounce);
    const lv_point_precise_t neck = at(f.centerX + sway * 1.6f, HIP_Y - TORSO + bounce);
    const lv_point_precise_t shoulder = at(neck.x, neck.y + 8);

    f.points[0][0] = neck;
    f.points[0][1] = hip;
    f.points[0][2] = hip;

    // Arme: abwechselnd hoch in die Luft und angewinkelt
    const lv_point_precise_t leftElbow = limb(shoulder, UPPER_ARM, 200 + 50 * s);
    f.points[1][0] = shoulder;
    f.points[1][1] = leftElbow;
    f.points[1][2] = limb(leftElbow, LOWER_ARM, 230 + 60 * s);
    const lv_point_precise_t rightElbow = limb(shoulder, UPPER_ARM, -20 + 50 * s);
    f.points[2][0] = shoulder;
    f.points[2][1] = rightElbow;
    f.points[2][2] = limb(rightElbow, LOWER_ARM, -50 + 60 * s);

    // Beine: im Wechsel Knie hoch
    const lv_point_precise_t leftKnee = limb(hip, THIGH, 110 + 25 * c);
    f.points[3][0] = hip;
    f.points[3][1] = leftKnee;
    f.points[3][2] = limb(leftKnee, SHIN, 95 + 10 * c);
    const lv_point_precise_t rightKnee = limb(hip, THIGH, 70 + 25 * c);
    f.points[4][0] = hip;
    f.points[4][1] = rightKnee;
    f.points[4][2] = limb(rightKnee, SHIN, 85 + 10 * c);

    const lv_color_t color = lv_color_hsv_to_rgb(hue % 360, 75, 100);
    for (uint8_t i = 0; i < 5; i++) {
        lv_line_set_points(f.lines[i], f.points[i], 3);
        lv_obj_set_style_line_color(f.lines[i], color, 0);
    }
    lv_obj_set_pos(f.head, static_cast<int32_t>(neck.x - HEAD_SIZE / 2.0f),
                   static_cast<int32_t>(neck.y - HEAD_SIZE - 4));
    lv_obj_set_style_bg_color(f.head, color, 0);
}

// ---------- Takt ----------

void frame(lv_timer_t *) {
    t += 0.32f;
    if (t > 2 * PI_F * 100) {
        t -= 2 * PI_F * 100;
    }
    if (background != nullptr) {
        moveConfetti();
        moveStreamers();
        moveBalloons();
        moveDiscoBall();
    }
    if (dancerBox != nullptr) {
        const uint16_t hue = static_cast<uint16_t>(t * 18);
        pose(figures[0], hue);
        pose(figures[1], hue + 160);
    }
}

void ensureTimer() {
    if (timer == nullptr) {
        timer = lv_timer_create(frame, FRAME_MS, nullptr);
        lv_timer_pause(timer);
    }
}

}  // namespace

lv_obj_t *createBackground(lv_obj_t *root) {
    screenWidth = lv_display_get_horizontal_resolution(nullptr);
    screenHeight = lv_display_get_vertical_resolution(nullptr);

    background = lv_obj_create(root);
    lv_obj_remove_style_all(background);
    lv_obj_set_size(background, screenWidth, screenHeight);
    lv_obj_set_pos(background, 0, 0);
    lv_obj_set_clickable(background, false);
    lv_obj_set_scrollable(background, false);

    // Konfetti zuerst, es faellt hinter allem anderen
    for (uint8_t i = 0; i < CONFETTI_COUNT; i++) {
        Confetti &c = confetti[i];
        c.obj = makeShape(background, 7, 4, 1);
        lv_obj_set_style_bg_color(c.obj, lv_color_hex(PARTY_COLORS[i % PARTY_COLOR_COUNT]), 0);
        resetConfetti(c, true);
    }

    // Luftschlangen aus den oberen Ecken
    const float starts[STREAMER_COUNT] = {10, 34, static_cast<float>(screenWidth) - 34,
                                          static_cast<float>(screenWidth) - 10};
    for (uint8_t i = 0; i < STREAMER_COUNT; i++) {
        Streamer &s = streamers[i];
        s.line = makeLine(background, 4);
        lv_obj_set_style_line_color(s.line, lv_color_hex(PARTY_COLORS[(i * 2 + 1) % PARTY_COLOR_COUNT]), 0);
        s.startX = starts[i];
        s.length = static_cast<float>(110 + (i % 2) * 40);
        s.amplitude = 7;
        s.phase = i * 1.3f;
    }

    // Luftballons unten in den Ecken
    const float balloonX[BALLOON_COUNT] = {8, 40, static_cast<float>(screenWidth) - 8 - BALLOON_W};
    // Unterhalb des Texts, wo sonst das Feld "Zum Anfragen tippen" steht
    const float balloonY[BALLOON_COUNT] = {static_cast<float>(screenHeight) - 116,
                                           static_cast<float>(screenHeight) - 92,
                                           static_cast<float>(screenHeight) - 106};
    const uint32_t balloonColor[BALLOON_COUNT] = {0xFF4D6D, 0xFFC93C, 0x4CC9F0};
    for (uint8_t i = 0; i < BALLOON_COUNT; i++) {
        Balloon &b = balloons[i];
        b.string = makeLine(background, 2);
        lv_obj_set_style_line_color(b.string, lv_color_hex(0xC9D1D9), 0);
        b.body = makeShape(background, BALLOON_W, BALLOON_H, LV_RADIUS_CIRCLE);
        lv_obj_set_style_bg_color(b.body, lv_color_hex(balloonColor[i]), 0);
        b.shine = makeShape(background, 6, 9, LV_RADIUS_CIRCLE);
        lv_obj_set_style_bg_color(b.shine, lv_color_hex(0xFFFFFF), 0);
        lv_obj_set_style_bg_opa(b.shine, LV_OPA_60, 0);
        b.x = balloonX[i];
        b.y = balloonY[i];
        b.phase = i * 2.1f;
    }

    // Discokugel oben in der Mitte, an einer Schnur
    const int32_t ballX = (screenWidth - BALL_SIZE) / 2;
    const int32_t ballY = 22;
    ballString = makeLine(background, 2);
    lv_obj_set_style_line_color(ballString, lv_color_hex(0x8B96A3), 0);
    ballStringPoints[0] = at(screenWidth / 2.0f, 0);
    ballStringPoints[1] = at(screenWidth / 2.0f, ballY);
    lv_line_set_points(ballString, ballStringPoints, 2);

    ball = makeShape(background, BALL_SIZE, BALL_SIZE, LV_RADIUS_CIRCLE);
    lv_obj_set_pos(ball, ballX, ballY);
    lv_obj_set_style_bg_color(ball, lv_color_hex(0x2A3138), 0);
    lv_obj_set_style_clip_corner(ball, true, 0);
    const int32_t offset = (BALL_SIZE - FACETS_PER_ROW * FACET) / 2;
    for (uint8_t row = 0; row < FACETS_PER_ROW; row++) {
        for (uint8_t col = 0; col < FACETS_PER_ROW; col++) {
            lv_obj_t *f = makeShape(ball, FACET - 1, FACET - 1, 0);
            lv_obj_set_pos(f, offset + col * FACET, offset + row * FACET);
            facets[row * FACETS_PER_ROW + col] = f;
        }
    }

    // Funkeln rund um die Kugel
    const int32_t sparkleX[SPARKLE_COUNT] = {ballX - 22, ballX + BALL_SIZE + 14, ballX - 10,
                                             ballX + BALL_SIZE + 4};
    const int32_t sparkleY[SPARKLE_COUNT] = {ballY + 6, ballY + 12, ballY + BALL_SIZE + 6,
                                             ballY + BALL_SIZE + 10};
    for (uint8_t i = 0; i < SPARKLE_COUNT; i++) {
        sparkles[i] = makeShape(background, 5, 5, 1);
        lv_obj_set_pos(sparkles[i], sparkleX[i], sparkleY[i]);
        lv_obj_set_style_bg_color(sparkles[i], lv_color_hex(0xFFFFFF), 0);
    }

    lv_obj_set_hidden(background, true);
    ensureTimer();
    frame(nullptr);
    return background;
}

lv_obj_t *createDancers(lv_obj_t *parent) {
    dancerBox = lv_obj_create(parent);
    lv_obj_remove_style_all(dancerBox);
    lv_obj_set_size(dancerBox, DANCER_BOX_W, DANCER_BOX_H);
    lv_obj_set_clickable(dancerBox, false);
    lv_obj_set_scrollable(dancerBox, false);

    for (Figure &f : figures) {
        for (lv_obj_t *&line : f.lines) {
            line = makeLine(dancerBox, LINE_WIDTH);
        }
        f.head = makeShape(dancerBox, HEAD_SIZE, HEAD_SIZE, LV_RADIUS_CIRCLE);
    }
    lv_obj_set_hidden(dancerBox, true);
    ensureTimer();
    frame(nullptr);
    return dancerBox;
}

void setVisible(bool visible) {
    for (lv_obj_t *o : {background, dancerBox}) {
        if (o == nullptr) {
            continue;
        }
        lv_obj_set_hidden(o, !visible);
    }
    if (timer != nullptr) {
        if (visible) {
            lv_timer_resume(timer);
        } else {
            lv_timer_pause(timer);
        }
    }
}

}  // namespace party
