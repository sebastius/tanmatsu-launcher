#pragma once

#include "gui_style.h"
#include "pax_types.h"
#include "sdkconfig.h"
#include "theme_derive.h"

// Builds the theme from the settings (base color, accent, light or dark; see THEMES.md)
void         theme_initialize(void);
gui_theme_t* get_theme(void);

// The colors used when the user has chosen none: from the device identity on Tanmatsu, blue with an orange accent
// on Hackaday 2025, black with a purple accent on MCH2022, black elsewhere.
// out_accent is THEME_COLOR_NONE for the default accent.
void theme_get_automatic_colors(pax_col_t* out_base, pax_col_t* out_accent);

// Dark mode when the user has chosen none: on for Tanmatsu (except the orange cyberdeck variant), MCH2022 and
// Hackaday 2025, off elsewhere
bool theme_get_automatic_dark(void);

// The derivation inputs from the settings, with automatic colors resolved
void theme_get_input(theme_input_t* out);

// The background pattern (GUI_BACKGROUND_*); apply with theme_initialize(). When none has been chosen: hexagons on
// Tanmatsu with a known case color other than cyberdeck, on Hackaday 2025 and on MCH2022, plain elsewhere.
uint8_t theme_get_background(void);
// The patterns offered: the grid and circles only on the WHY2025 badge
#if defined(CONFIG_BSP_TARGET_WHY2025)
#define THEME_BACKGROUND_CHOICES GUI_BACKGROUND_COUNT
#else
#define THEME_BACKGROUND_CHOICES (GUI_BACKGROUND_CYBERDECK + 1)
#endif
void    theme_set_background(uint8_t pattern);

// WHY2025 badge: decorated "hacker" styles over the colors above (a background grid, panels, a shell prompt in the
// header), stored in theme.style. THEME_STYLE_NONE: the plain theme.
#define THEME_STYLE_NONE     0
#define THEME_STYLE_TERMINAL 1
#define THEME_STYLE_NEON     2
#define THEME_STYLE_AMBER    3
#define THEME_STYLE_COUNT    4
uint8_t     theme_get_style(void);
void        theme_set_style(uint8_t style);
char const* theme_style_name(uint8_t style);
