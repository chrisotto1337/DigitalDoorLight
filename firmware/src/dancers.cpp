#include "dancers.h"

#include <math.h>

namespace dancers {

namespace {

constexpr int32_t BOX_WIDTH = 208;
constexpr int32_t BOX_HEIGHT = 190;
constexpr uint32_t FRAME_MS = 80;  // gut 12 Bilder pro Sekunde
constexpr int32_t LINE_WIDTH = 8;
constexpr int32_t HEAD_SIZE = 30;

// Masse einer Figur, von der Huefte aus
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

Figure figures[2] = {{58, 0, nullptr, {}, {}}, {150, 3.14159f, nullptr, {}, {}}};
lv_obj_t *box = nullptr;
lv_timer_t *timer = nullptr;
float t = 0;

lv_point_precise_t at(float x, float y) {
    return {static_cast<lv_value_precise_t>(x), static_cast<lv_value_precise_t>(y)};
}

// Ein Gelenk: von start aus mit Laenge und Winkel (Grad, 0 = rechts, 90 = unten)
lv_point_precise_t limb(const lv_point_precise_t &start, float length, float degrees) {
    const float r = degrees * 3.14159f / 180.0f;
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

void frame(lv_timer_t *) {
    t += 0.32f;
    if (t > 6.28318f * 100) {
        t -= 6.28318f * 100;
    }
    const uint16_t hue = static_cast<uint16_t>(t * 18);
    pose(figures[0], hue);
    pose(figures[1], hue + 160);
}

}  // namespace

lv_obj_t *create(lv_obj_t *parent) {
    box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, BOX_WIDTH, BOX_HEIGHT);
    lv_obj_set_clickable(box, false);
    lv_obj_set_scrollable(box, false);

    for (Figure &f : figures) {
        for (lv_obj_t *&line : f.lines) {
            line = lv_line_create(box);
            lv_obj_set_pos(line, 0, 0);
            lv_obj_set_clickable(line, false);
            lv_obj_set_style_line_width(line, LINE_WIDTH, 0);
            lv_obj_set_style_line_rounded(line, true, 0);
        }
        f.head = lv_obj_create(box);
        lv_obj_remove_style_all(f.head);
        lv_obj_set_size(f.head, HEAD_SIZE, HEAD_SIZE);
        lv_obj_set_style_radius(f.head, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(f.head, LV_OPA_COVER, 0);
        lv_obj_set_clickable(f.head, false);
    }
    frame(nullptr);

    timer = lv_timer_create(frame, FRAME_MS, nullptr);
    lv_timer_pause(timer);
    return box;
}

void setRunning(bool running) {
    if (timer == nullptr) {
        return;
    }
    if (running) {
        lv_timer_resume(timer);
    } else {
        lv_timer_pause(timer);
    }
}

}  // namespace dancers
