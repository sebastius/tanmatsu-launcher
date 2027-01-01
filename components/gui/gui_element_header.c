#include "gui_element_header.h"
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "gui_background.h"
#include "gui_element_icontext.h"
#include "pax_gfx.h"

void gui_header_draw(pax_buf_t* pax_buffer, gui_theme_t* theme, gui_element_icontext_t* left, size_t left_count,
                     gui_element_icontext_t* right, size_t right_count) {
    gui_element_style_t* style = &theme->header;

    int buffer_width = pax_buf_get_width(pax_buffer);
    int box_height   = style->height + (style->vertical_margin * 2);

    if (theme->fancy) {
        // a panel with a glowing line, and the title as a shell prompt: root@why2025:~/apps$ _
        const gui_palette_t* p = &style->palette;
        pax_simple_rect(pax_buffer, gui_mix(p->color_background, p->color_foreground, 18), 0, 0, buffer_width,
                        box_height);
        pax_simple_rect(pax_buffer, gui_mix(p->color_background, p->color_highlight_primary, 90), 0, box_height - 4,
                        buffer_width, 2);
        pax_simple_rect(pax_buffer, p->color_highlight_primary, 0, box_height - 2, buffer_width, 2);
        int x = style->horizontal_margin;
        if (left_count > 0 && left[0].text) {
            char dir[48] = {0};
            size_t n = 0;
            for (const char* c = left[0].text; *c && n < sizeof(dir) - 1; c++)
                dir[n++] = (*c >= 'A' && *c <= 'Z') ? *c + 32 : (*c == ' ' ? '_' : *c);
            bool home = strcmp(dir, "home") == 0;
            char user[64], path[64];
            snprintf(user, sizeof(user), "root@%s", theme->prompt_host ? theme->prompt_host : "badge");
            snprintf(path, sizeof(path), home ? ":~" : ":~/%s", dir);
            float ty = ((float)(box_height - style->text_height)) / 2.0f;
            if (left[0].icon) {
                pax_draw_image(pax_buffer, left[0].icon, x, (box_height - pax_buf_get_height(left[0].icon)) / 2);
                x += pax_buf_get_width(left[0].icon) + 8;
            }
            x += pax_draw_text(pax_buffer, p->color_highlight_primary, style->text_font, style->text_height, x, ty, user).x;
            x += pax_draw_text(pax_buffer, p->color_highlight_secondary, style->text_font, style->text_height, x, ty, path).x;
            x += pax_draw_text(pax_buffer, p->color_foreground, style->text_font, style->text_height, x, ty, "$ ").x;
            pax_simple_rect(pax_buffer, p->color_foreground, x, ty + 2, style->text_height / 2, style->text_height - 2);
        }
    } else {
        gui_background_fill(pax_buffer, theme, style->horizontal_margin, style->vertical_margin,
                            buffer_width - (style->horizontal_margin * 2), box_height);

        pax_draw_line(pax_buffer, style->palette.color_foreground, style->horizontal_margin, box_height,
                      buffer_width - (style->horizontal_margin * 2), box_height);

        int x = style->horizontal_margin + style->horizontal_padding;
        for (size_t i = 0; i < left_count; i++) {
            x += gui_icontext_draw(pax_buffer, style, x, 0, &left[i], style->horizontal_padding, box_height);
        }
    }

    // Text without an icon (the clock, AppFS) is kept apart from its neighbours, which may end in text themselves
    int gap = style->text_height / 2;
    int x   = buffer_width - style->horizontal_margin;
    for (size_t i = 0; i < right_count; i++) {
        bool text_only = right[i].icon == NULL && right[i].text != NULL && right[i].text[0] != '\0';
        if (text_only && i > 0) {
            x -= gap;
        }
        x -= gui_icontext_width(style, buffer_width, 0, &right[i], style->horizontal_padding);
        gui_icontext_draw(pax_buffer, style, x - style->horizontal_padding, 0, &right[i], style->horizontal_padding,
                          box_height);
        if (text_only) {
            x -= gap;
        }
    }
}
