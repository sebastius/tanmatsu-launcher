#pragma once

#include "gui_style.h"

void         theme_initialize(void);
gui_theme_t* get_theme(void);

#include <stdint.h>
#include "pax_types.h"

// Themes of this launcher, stored in owner.theme next to theme_setting_t (which ends below 100)
#define THEME_TERMINAL 100
#define THEME_NEON     101
#define THEME_AMBER    102

uint32_t  theme_current(void);     // the chosen theme, or this device's default
pax_col_t theme_icon_color(void);  // colour to tint the icons with, 0: keep them as they are
