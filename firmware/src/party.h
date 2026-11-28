#pragma once

#include <lvgl.h>

// Party-Screen: zwei tanzende Strichmaennchen, dazu Discokugel, Luftschlangen,
// Luftballons und fallendes Konfetti. Alles bewegt sich, das schont nebenbei
// das AMOLED.
namespace party {

// Deko ueber den ganzen Bildschirm. Als Erstes auf root anlegen, damit sie
// hinter Text und Figuren liegt.
lv_obj_t *createBackground(lv_obj_t *root);

// Die beiden Figuren in einem eigenen Kasten, fuer die mittlere Spalte.
lv_obj_t *createDancers(lv_obj_t *parent);

// Zeigen und bewegen, oder ausblenden und anhalten.
void setVisible(bool visible);

}  // namespace party
