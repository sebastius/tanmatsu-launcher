#include "chakrapetchmedium.h"
#include "common/theme.h"
#include "gui_style.h"
#include "nvs_settings.h"
#include "nvs_settings_helpers.h"
#include "pax_gfx.h"
#include "rajdhani.h"
#include "sdkconfig.h"

gui_theme_t theme = {0};

uint32_t theme_current(void) {
#if defined(CONFIG_BSP_TARGET_WHY2025)
    uint32_t def = THEME_TERMINAL;
#else
    uint32_t def = THEME_BLACK;
#endif
    uint32_t value = def;
    nvs_settings_get_u32("owner.theme", def, &value);
    return value;
}

pax_col_t theme_icon_color(void) {
    return theme_current() == THEME_BLACK ? 0 : theme.palette.color_foreground;
}

void theme_initialize(void) {
    gui_palette_t palette = {
        .color_foreground          = 0xFF340132,  // #340132
        .color_background          = 0xFFEEEAEE,  // #EEEAEE
        .color_active_foreground   = 0xFF340132,  // #340132
        .color_active_background   = 0xFFFFFFFF,  // #FFFFFF
        .color_highlight_primary   = 0xFF01BC99,  // #01BC99
        .color_highlight_secondary = 0xFFFFCF53,  // #FFCF53
        .color_highlight_tertiary  = 0xFFFF017F,  // #FF017F
    };

    uint32_t theme_setting = theme_current();
    bool     fancy         = false;

    if (theme_setting == THEME_TERMINAL) {
        fancy                             = true;
        palette.color_foreground          = 0xFF39FF7A;  // phosphor green
        palette.color_background          = 0xFF040A06;
        palette.color_active_foreground   = 0xFFC8FFD8;
        palette.color_active_background   = 0xFF0C2A16;
        palette.color_highlight_primary   = 0xFF39FF7A;
        palette.color_highlight_secondary = 0xFFFFB000;  // amber
        palette.color_highlight_tertiary  = 0xFF00E5FF;  // cyan
    } else if (theme_setting == THEME_NEON) {
        fancy                             = true;
        palette.color_foreground          = 0xFF00F0FF;  // cyan
        palette.color_background          = 0xFF0D0221;  // deep violet
        palette.color_active_foreground   = 0xFFFFFFFF;
        palette.color_active_background   = 0xFF2A0B4A;
        palette.color_highlight_primary   = 0xFFFF2BD6;  // magenta
        palette.color_highlight_secondary = 0xFF00F0FF;
        palette.color_highlight_tertiary  = 0xFFFFE600;  // yellow
    } else if (theme_setting == THEME_AMBER) {
        fancy                             = true;
        palette.color_foreground          = 0xFFFFB000;  // amber CRT
        palette.color_background          = 0xFF0C0700;
        palette.color_active_foreground   = 0xFFFFE2A8;
        palette.color_active_background   = 0xFF2E1D00;
        palette.color_highlight_primary   = 0xFFFFB000;
        palette.color_highlight_secondary = 0xFFFF6A00;  // orange
        palette.color_highlight_tertiary  = 0xFFFFF1C2;
    } else if (theme_setting == THEME_WHITE) {
        palette.color_foreground          = 0xFFFFFFFF;  // #FFFFFF
        palette.color_background          = 0xFF000000;  // #000000
        palette.color_active_foreground   = 0xFFFFFFFF;  // #FFFFFF
        palette.color_active_background   = 0xFF000000;  // #000000
        palette.color_highlight_primary   = 0xFF71B7B4;  // #71B7B4
        palette.color_highlight_secondary = 0xFFCFED58;  // #CFED58
        palette.color_highlight_tertiary  = 0xFFFE6158;  // #FE6158
    } else if (theme_setting == THEME_RED) {
        palette.color_foreground          = 0xFFC62828;  // #C62828
        palette.color_background          = 0xFFEEEAEE;  // #EEEAEE
        palette.color_active_foreground   = 0xFFC62828;  // #C62828
        palette.color_active_background   = 0xFFFFFFFF;  // #FFFFFF
        palette.color_highlight_primary   = 0xFF01BC99;  // #01BC99
        palette.color_highlight_secondary = 0xFFFFCF53;  // #FFCF53
        palette.color_highlight_tertiary  = 0xFFFF017F;  // #FF017F
    } else if (theme_setting == THEME_BLUE) {
        palette.color_foreground          = 0xFF283593;  // #283593
        palette.color_background          = 0xFFEEEAEE;  // #EEEAEE
        palette.color_active_foreground   = 0xFF283593;  // #283593
        palette.color_active_background   = 0xFFFFFFFF;  // #FFFFFF
        palette.color_highlight_primary   = 0xFF01BC99;  // #01BC99
        palette.color_highlight_secondary = 0xFFFFCF53;  // #FFCF53
        palette.color_highlight_tertiary  = 0xFFFF017F;  // #FF017F
    } else if (theme_setting == THEME_PURPLE) {
        palette.color_foreground          = 0xFF6A1B9A;  // #6A1B9A
        palette.color_background          = 0xFFEEEAEE;  // #EEEAEE
        palette.color_active_foreground   = 0xFF6A1B9A;  // #6A1B9A
        palette.color_active_background   = 0xFFFFFFFF;  // #FFFFFF
        palette.color_highlight_primary   = 0xFF01BC99;  // #01BC99
        palette.color_highlight_secondary = 0xFFFFCF53;  // #FFCF53
        palette.color_highlight_tertiary  = 0xFFFF017F;  // #FF017F
    } else if (theme_setting == THEME_ORANGE) {
        palette.color_foreground          = 0xFFEF6C00;  // #EF6C00
        palette.color_background          = 0xFFEEEAEE;  // #EEEAEE
        palette.color_active_foreground   = 0xFFEF6C00;  // #EF6C00
        palette.color_active_background   = 0xFFFFFFFF;  // #FFFFFF
        palette.color_highlight_primary   = 0xFF01BC99;  // #01BC99
        palette.color_highlight_secondary = 0xFFFFCF53;  // #FFCF53
        palette.color_highlight_tertiary  = 0xFFFF017F;  // #FF017F
    } else if (theme_setting == THEME_GREEN) {
        palette.color_foreground          = 0xFF2E7D32;  // #2E7D32
        palette.color_background          = 0xFFEEEAEE;  // #EEEAEE
        palette.color_active_foreground   = 0xFF2E7D32;  // #2E7D32
        palette.color_active_background   = 0xFFFFFFFF;  // #FFFFFF
        palette.color_highlight_primary   = 0xFF01BC99;  // #01BC99
        palette.color_highlight_secondary = 0xFFFFCF53;  // #FFCF53
        palette.color_highlight_tertiary  = 0xFFFF017F;  // #FF017F
    } else if (theme_setting == THEME_YELLOW) {
        palette.color_foreground          = 0xFFFFEB3B;  // #FFEB3B
        palette.color_background          = 0xFF000000;  // #000000
        palette.color_active_foreground   = 0xFFFFEB3B;  // #FFEB3B
        palette.color_active_background   = 0xFF000000;  // #000000
        palette.color_highlight_primary   = 0xFF01BC99;  // #01BC99
        palette.color_highlight_secondary = 0xFFFFCF53;  // #FFCF53
        palette.color_highlight_tertiary  = 0xFFFF017F;  // #FF017F
    } else if (theme_setting == THEME_C_BLUE) {
        palette.color_foreground          = 0xFF081fb8;  // #081fb8
        palette.color_background          = 0xFFEEEAEE;  // #EEEAEE
        palette.color_active_foreground   = 0xFF081fb8;  // #081fb8
        palette.color_active_background   = 0xFFFFFFFF;  // #FFFFFF
        palette.color_highlight_primary   = 0xFF01BC99;  // #01BC99
        palette.color_highlight_secondary = 0xFFFFCF53;  // #FFCF53
        palette.color_highlight_tertiary  = 0xFFFF017F;  // #FF017F
    } else if (theme_setting == THEME_C_RED) {
        palette.color_foreground          = 0xFFCD1C33;  // #CD1C33
        palette.color_background          = 0xFFEEEAEE;  // #EEEAEE
        palette.color_active_foreground   = 0xFFCD1C33;  // #CD1C33
        palette.color_active_background   = 0xFFFFFFFF;  // #FFFFFF
        palette.color_highlight_primary   = 0xFF01BC99;  // #01BC99
        palette.color_highlight_secondary = 0xFFFFCF53;  // #FFCF53
        palette.color_highlight_tertiary  = 0xFFFF017F;  // #FF017F
    }

#if defined(CONFIG_BSP_TARGET_KAMI)
    // Override for e-paper (red/black) devices
    palette.color_foreground          = 1;
    palette.color_background          = 0;
    palette.color_active_foreground   = 2;
    palette.color_active_background   = 0;
    palette.color_highlight_primary   = 2;
    palette.color_highlight_secondary = 2;
    palette.color_highlight_tertiary  = 2;
#endif

    memcpy((void*)&theme.palette, &palette, sizeof(gui_palette_t));
    memcpy((void*)&theme.footer.palette, &palette, sizeof(gui_palette_t));
    memcpy((void*)&theme.header.palette, &palette, sizeof(gui_palette_t));
    memcpy((void*)&theme.menu.palette, &palette, sizeof(gui_palette_t));
    memcpy((void*)&theme.progressbar.palette, &palette, sizeof(gui_palette_t));
    memcpy((void*)&theme.chat.palette, &palette, sizeof(gui_palette_t));

    theme.footer.height                  = 32;
    theme.footer.vertical_margin         = 7;
    theme.footer.horizontal_margin       = 20;
    theme.footer.text_height             = 16;
    theme.footer.vertical_padding        = 20;
    theme.footer.horizontal_padding      = 0;
    theme.footer.text_font               = &chakrapetchmedium;
    theme.header.height                  = 32;
    theme.header.vertical_margin         = 7;
    theme.header.horizontal_margin       = 20;
    theme.header.text_height             = 16;
    theme.header.vertical_padding        = 20;
    theme.header.horizontal_padding      = 0;
    theme.header.text_font               = &chakrapetchmedium;
    theme.menu.height                    = 480 - 64;
    theme.menu.vertical_margin           = 20;
    theme.menu.horizontal_margin         = 30;
    theme.menu.text_height               = 16;
    theme.menu.vertical_padding          = 6;
    theme.menu.horizontal_padding        = 6;
    theme.menu.text_font                 = &chakrapetchmedium;
    theme.menu.list_entry_height         = 32;
    theme.menu.grid_horizontal_count     = 4;
    theme.menu.grid_vertical_count       = 3;
    theme.progressbar.vertical_margin    = 5;
    theme.progressbar.horizontal_margin  = 5;
    theme.progressbar.vertical_padding   = 5;
    theme.progressbar.horizontal_padding = 5;
    theme.progressbar.height             = 32;
    theme.chat.height                    = 480 - 64;
    theme.chat.vertical_margin           = 20;
    theme.chat.horizontal_margin         = 30;
    theme.chat.text_height               = 24;
    theme.chat.vertical_padding          = 6;
    theme.chat.horizontal_padding        = 6;
    theme.chat.text_font                 = &rajdhani;
    theme.chat.list_entry_height         = 64;

    theme.show_clock = true;
    theme.fancy      = fancy;
#if defined(CONFIG_BSP_TARGET_WHY2025)
    theme.prompt_host = "why2025";
#else
    theme.prompt_host = "tanmatsu";
#endif

#if defined(CONFIG_BSP_TARGET_MCH2022)
    theme.footer.height             = 24;
    theme.footer.vertical_margin    = 0;
    theme.footer.horizontal_margin  = 0;
    theme.footer.text_height        = 18;
    theme.footer.vertical_padding   = 0;
    theme.footer.horizontal_padding = 0;
    theme.footer.text_font          = pax_font_saira_regular;

    theme.header.height             = 32;
    theme.header.vertical_margin    = 0;
    theme.header.horizontal_margin  = 0;
    theme.header.text_height        = 18;
    theme.header.vertical_padding   = 0;
    theme.header.horizontal_padding = 0;
    theme.header.text_font          = pax_font_saira_regular;

    theme.menu.height                = 240 - 32 - 16;
    theme.menu.vertical_margin       = 0;
    theme.menu.horizontal_margin     = 0;
    theme.menu.text_height           = 18;
    theme.menu.vertical_padding      = 3;
    theme.menu.horizontal_padding    = 3;
    theme.menu.text_font             = pax_font_saira_regular;
    theme.menu.list_entry_height     = 32;
    theme.menu.grid_horizontal_count = 3;
    theme.menu.grid_vertical_count   = 3;
#endif

#if defined(CONFIG_BSP_TARGET_KAMI)
    theme.footer.height             = 16;
    theme.footer.vertical_margin    = 0;
    theme.footer.horizontal_margin  = 0;
    theme.footer.text_height        = 14;
    theme.footer.vertical_padding   = 0;
    theme.footer.horizontal_padding = 0;
    theme.footer.text_font          = pax_font_saira_regular;

    theme.header.height             = 16;
    theme.header.vertical_margin    = 0;
    theme.header.horizontal_margin  = 0;
    theme.header.text_height        = 14;
    theme.header.vertical_padding   = 0;
    theme.header.horizontal_padding = 0;
    theme.header.text_font          = pax_font_saira_regular;

    theme.menu.height                = 128 - 16 - 16;
    theme.menu.vertical_margin       = 0;
    theme.menu.horizontal_margin     = 0;
    theme.menu.text_height           = 16;
    theme.menu.vertical_padding      = 0;
    theme.menu.horizontal_padding    = 0;
    theme.menu.text_font             = pax_font_saira_regular;
    theme.menu.list_entry_height     = 32;
    theme.menu.grid_horizontal_count = 4;
    theme.menu.grid_vertical_count   = 2;

    theme.show_clock = false;
#endif

#if defined(CONFIG_BSP_TARGET_HACKADAY2025)
    theme.footer.height             = 32;
    theme.footer.vertical_margin    = 0;
    theme.footer.horizontal_margin  = 0;
    theme.footer.text_height        = 18;
    theme.footer.vertical_padding   = 0;
    theme.footer.horizontal_padding = 0;
    theme.footer.text_font          = pax_font_saira_regular;

    theme.header.height             = 32;
    theme.header.vertical_margin    = 0;
    theme.header.horizontal_margin  = 0;
    theme.header.text_height        = 18;
    theme.header.vertical_padding   = 0;
    theme.header.horizontal_padding = 0;
    theme.header.text_font          = pax_font_saira_regular;

    theme.menu.height                = 240 - 32 - 16;
    theme.menu.vertical_margin       = 0;
    theme.menu.horizontal_margin     = 0;
    theme.menu.text_height           = 16;
    theme.menu.vertical_padding      = 3;
    theme.menu.horizontal_padding    = 3;
    theme.menu.text_font             = pax_font_saira_regular;
    theme.menu.list_entry_height     = 32;
    theme.menu.grid_horizontal_count = 3;
    theme.menu.grid_vertical_count   = 1;
#endif
}

gui_theme_t* get_theme(void) {
    return (gui_theme_t*)&theme;
}
