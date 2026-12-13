#pragma once
#include "lvgl.h"
void ui_init(lv_display_t *disp);       // builds all pages + the update timer (call with the LVGL lock held)
void ui_next_page(void);                // thread-safe (takes the LVGL lock)
void ui_cycle_brightness(void);         // thread-safe
