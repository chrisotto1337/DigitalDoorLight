#pragma once

#include <lvgl.h>

// Zwei tanzende Strichmaennchen fuer den Party-Screen. Die Farben wandern
// durch den Regenbogen, die Bewegung schont nebenbei das AMOLED.
namespace dancers {

// Legt die Figuren in einem eigenen Kasten unter parent an.
lv_obj_t *create(lv_obj_t *parent);

// Tanzen an oder aus. Aus spart Rechenzeit, wenn der Screen nicht zu sehen ist.
void setRunning(bool running);

}  // namespace dancers
