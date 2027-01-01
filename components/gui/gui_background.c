#include "gui_background.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "sdkconfig.h"
#include "esp_random.h"
#include "pax_matrix.h"
#include "pax_orientation.h"

#define HEX_RADIUS 26.0f
#define HEX_DX     (1.7320508f * HEX_RADIUS)  // sqrt(3) * radius
#define HEX_DY     (1.5f * HEX_RADIUS)

static uint32_t hex_hash(int row, int col, uint32_t seed) {
    uint32_t hash  = ((uint32_t)(row + 7) * 73856093u ^ (uint32_t)(col + 7) * 19349663u) + seed;
    hash          ^= hash >> 13;
    hash          *= 0x5bd1e995u;
    return hash ^ (hash >> 15);
}

// A faint honeycomb in the text color; about one in 23 hexagons, different ones every time the pattern is drawn, is
// highlighted in the accent or the text color.
static void draw_hexagons(pax_buf_t* buffer, gui_theme_t const* theme) {
    uint32_t  seed         = esp_random();
    pax_col_t bg           = theme->palette.color_background;
    pax_col_t line         = pax_col_lerp(28, bg, theme->palette.color_foreground);
    pax_col_t highlight[3] = {
        pax_col_lerp(150, bg, theme->palette.color_highlight_primary),
        pax_col_lerp(80, bg, theme->palette.color_highlight_primary),
        pax_col_lerp(90, bg, theme->palette.color_foreground),
    };
    float px[6], py[6];  // Corners, pointy top, clockwise
    for (int i = 0; i < 6; i++) {
        float angle = (float)M_PI / 3.0f * i - (float)M_PI / 2.0f;
        px[i]       = HEX_RADIUS * cosf(angle);
        py[i]       = HEX_RADIUS * sinf(angle);
    }
    int rows = (int)ceilf(pax_buf_get_height(buffer) / HEX_DY) + 1;
    int cols = (int)ceilf(pax_buf_get_width(buffer) / HEX_DX) + 1;
    // First the lines (each hexagon draws three edges, its neighbours the other three), then the highlights on top
    for (int pass = 0; pass < 2; pass++) {
        for (int row = -1; row <= rows; row++) {
            for (int col = -1; col <= cols + 1; col++) {
                uint32_t hash = hex_hash(row, col, seed);
                if (pass == 1 && hash % 23 != 0) {
                    continue;
                }
                float     cx = col * HEX_DX + ((row & 1) ? HEX_DX / 2 : 0), cy = row * HEX_DY;
                pax_col_t color = pass == 0 ? line : highlight[(hash >> 8) % 3];
                for (int i = pass == 0 ? 3 : 0; i < 6; i++) {
                    int j = (i + 1) % 6;
                    pax_draw_line(buffer, color, cx + px[i], cy + py[i], cx + px[j], cy + py[j]);
                }
            }
        }
    }
}

// The decorated styles' background: a faint grid, a bit brighter every fourth line
static void draw_grid(pax_buf_t* buffer, gui_theme_t const* theme) {
    int       w = pax_buf_get_width(buffer), h = pax_buf_get_height(buffer);
    pax_col_t c = pax_col_lerp(14, theme->palette.color_background, theme->palette.color_foreground);
    pax_col_t m = pax_col_lerp(30, theme->palette.color_background, theme->palette.color_foreground);
    for (int i = 0, x = 20; x < w; x += 40, i++) pax_simple_rect(buffer, i % 4 ? c : m, x, 0, 1, h);
    for (int i = 0, y = 20; y < h; y += 40, i++) pax_simple_rect(buffer, i % 4 ? c : m, 0, y, w, 1);
}

#if defined(CONFIG_BSP_TARGET_WHY2025)
#include "why_front_art.h"

static int16_t front_i16(uint8_t const* p) {
    return (int16_t)(p[0] | (p[1] << 8));
}

// The display's active area: 71.93 mm square (720 pixels of 0.0999 mm), exactly the front panel's cut-out
#define WHY_FRONT_ACTIVE_MM 71.93f

// What the front panel would show behind the display (why_front_art.h), so its moon, rings and head run on across the
// screen: the moon filled with the even-odd rule, the rest as lines. Positions are millimetres from the display's
// centre, mapped onto the active area.
static void draw_front(pax_buf_t* buffer, gui_theme_t const* theme) {
    float     w = pax_buf_get_width(buffer), h = pax_buf_get_height(buffer);
    float     k  = fminf(w, h) / WHY_FRONT_ACTIVE_MM / WHY_FRONT_UNITS_PER_MM;  // Pixels per unit
    float     ox = w / 2, oy = h / 2;
    pax_col_t bg   = theme->palette.color_background;
    pax_col_t fill = pax_col_lerp(45, bg, theme->palette.color_foreground);
    pax_col_t line = pax_col_lerp(70, bg, theme->palette.color_foreground);

    // Fill: collect the edges, then for each row the spans between pairs of crossings
    enum { MAX_EDGES = 4096, MAX_X = 96 };
    int16_t (*edges)[4] = malloc(sizeof(int16_t[MAX_EDGES][4]));  // 32 kB: from the heap, not internal RAM
    int     n_edges     = 0;
    if (edges == NULL) return;
    int16_t        ymin = INT16_MAX, ymax = INT16_MIN;
    for (size_t at = 0; at + 6 <= sizeof(why_front_fill);) {
        uint16_t count = why_front_fill[at] | (why_front_fill[at + 1] << 8);
        int16_t  x = front_i16(&why_front_fill[at + 2]), y = front_i16(&why_front_fill[at + 4]);
        at += 6;
        for (uint16_t i = 1; i < count && at + 2 <= sizeof(why_front_fill); i++, at += 2) {
            int16_t nx = x + (int8_t)why_front_fill[at], ny = y + (int8_t)why_front_fill[at + 1];
            if (ny != y && n_edges < MAX_EDGES) {
                int16_t* e = edges[n_edges++];
                e[0] = x, e[1] = y, e[2] = nx, e[3] = ny;
                if (y < ymin) ymin = y;
                if (y > ymax) ymax = y;
                if (ny < ymin) ymin = ny;
                if (ny > ymax) ymax = ny;
            }
            x = nx, y = ny;
        }
    }
    int row0 = (int)floorf(oy + ymin * k), row1 = (int)ceilf(oy + ymax * k);
    for (int row = row0 < 0 ? 0 : row0; row <= row1 && row < h; row++) {
        float sy = (row + 0.5f - oy) / k;  // The row's centre in art units
        float xs[MAX_X];
        int   n = 0;
        for (int i = 0; i < n_edges && n < MAX_X; i++) {
            int16_t const* e  = edges[i];
            float          y0 = e[1], y1 = e[3];
            if ((sy >= y0) != (sy >= y1)) {
                xs[n++] = e[0] + (sy - y0) * (e[2] - e[0]) / (y1 - y0);
            }
        }
        for (int a = 1; a < n; a++) {  // Insertion sort: there are only a few
            float v = xs[a];
            int   b = a - 1;
            while (b >= 0 && xs[b] > v) xs[b + 1] = xs[b], b--;
            xs[b + 1] = v;
        }
        for (int a = 0; a + 1 < n; a += 2) {
            float x0 = ox + xs[a] * k, x1 = ox + xs[a + 1] * k;
            if (x1 - x0 >= 0.5f) pax_simple_rect(buffer, fill, x0, row, x1 - x0, 1);
        }
    }

    free(edges);

    for (size_t at = 0; at + 6 <= sizeof(why_front_lines);) {
        uint16_t count = why_front_lines[at] | (why_front_lines[at + 1] << 8);
        int16_t  x = front_i16(&why_front_lines[at + 2]), y = front_i16(&why_front_lines[at + 4]);
        at += 6;
        for (uint16_t i = 1; i < count && at + 2 <= sizeof(why_front_lines); i++, at += 2) {
            int16_t nx = x + (int8_t)why_front_lines[at], ny = y + (int8_t)why_front_lines[at + 1];
            pax_draw_line(buffer, line, ox + x * k, oy + y * k, ox + nx * k, oy + ny * k);
            x = nx, y = ny;
        }
    }
}
#endif

// After the cyberdeck front: a frame with 45 degree corners and an inner line that steps in like the one around its
// display, tabs on the edges, hazard stripes, vent slots and groups of three lines. Laid out for 800 x 480 and scaled.
static void draw_cyberdeck(pax_buf_t* buffer, gui_theme_t const* theme) {
    float     w = pax_buf_get_width(buffer), h = pax_buf_get_height(buffer), k = fminf(w / 800.0f, h / 480.0f);
    pax_col_t bg     = theme->palette.color_background;
    pax_col_t line   = pax_col_lerp(60, bg, theme->palette.color_foreground);
    pax_col_t faint  = pax_col_lerp(40, bg, theme->palette.color_foreground);
    pax_col_t accent = pax_col_lerp(150, bg, theme->palette.color_highlight_primary);
    pax_col_t soft   = pax_col_lerp(90, bg, theme->palette.color_highlight_primary);

    float top    = theme->header.height + theme->header.vertical_margin * 2 + 6 * k;
    float bottom = h - theme->footer.height - theme->footer.vertical_margin * 2 - 6 * k;
    float left = 8 * k, right = w - 8 * k, c = 18 * k;

    pax_vec2f frame[] = {{left + c, top},     {right - c, top},   {right, top + c},   {right, bottom - c},
                         {right - c, bottom}, {left + c, bottom}, {left, bottom - c}, {left, top + c}};
    pax_outline_shape(buffer, line, 8, frame);

    float     d = 5 * k, cc = c - d * 0.4142f, s = 7 * k;  // Inset corners: shorter by tan(22.5) * inset
    float     x0 = left + d, x1 = right - d, y0 = top + d, y1 = bottom - d, ys = y0 + (y1 - y0) * 0.38f;
    pax_vec2f inner[] = {{x0 + cc, y0},     {x1 - cc, y0},     {x1, y0 + cc},    {x1, y1 - cc}, {x1 - cc, y1},
                         {x0 + s + cc, y1}, {x0 + s, y1 - cc}, {x0 + s, ys + s}, {x0, ys},      {x0, y0 + cc}};
    pax_outline_shape(buffer, soft, 10, inner);

    float const tabs[] = {0.12f, 0.58f, 0.68f};  // Left: all three, right: the last two (A and B)
    for (int i = 0; i < 3; i++) {
        float y = top + (bottom - top) * tabs[i];
        pax_simple_rect(buffer, accent, left - 5 * k, y, 4 * k, 14 * k);
        if (i > 0) {
            pax_simple_rect(buffer, accent, right + k, y, 4 * k, 14 * k);
        }
    }
    pax_draw_tri(buffer, accent, left, bottom, left + c, bottom, left, bottom - c);
    pax_draw_tri(buffer, accent, right, bottom, right - c, bottom, right, bottom - c);

    for (int i = 0; i < 5; i++) {  // Hazard stripes
        float     sx = right - 22 * k, sw = 13 * k, sy = top + 34 * k + i * 17 * k, sh = 9 * k;
        pax_vec2f stripe[] = {{sx, sy + sw}, {sx + sw, sy}, {sx + sw, sy + sh}, {sx, sy + sw + sh}};
        pax_draw_shape(buffer, line, 4, stripe);
    }
    for (int i = 0; i < 6; i++) {  // Vent slots
        float y = bottom - c - 14 * k - i * 6 * k;
        pax_simple_rect(buffer, faint, left + 10 * k, y, 24 * k, 2 * k);
        pax_simple_rect(buffer, faint, right - 34 * k, y, 24 * k, 2 * k);
    }
    for (int i = 0; i < 3; i++) {  // Groups of three lines, top and bottom
        for (int side = -1; side <= 1; side += 2) {
            float x = side < 0 ? w / 2 - 180 * k : w / 2 + 70 * k;
            pax_simple_rect(buffer, soft, x, top + 8 * k + i * 4 * k, 110 * k, 1.5f * k);
            pax_simple_rect(buffer, soft, x, bottom - 8 * k - i * 4 * k, 110 * k, 1.5f * k);
        }
    }
}

// Drawing a pattern takes up to 100 ms, so it is drawn once into a buffer like the screen's (same size, format and
// orientation) and copied from there. It is drawn again when the pattern, the colors or the screen buffer change.
typedef struct {
    uint8_t           pattern;
    pax_col_t         background, foreground, accent;
    int               width, height;
    pax_buf_type_t    type;
    pax_orientation_t orientation;
    bool              reversed;
} cache_key_t;

static pax_buf_t   cache;
static bool        cache_valid;
static cache_key_t cache_key;

static void cache_free(void) {
    if (cache_valid) {
        pax_join();
        pax_buf_destroy(&cache);
        cache_valid = false;
    }
}

static bool cache_prepare(pax_buf_t* screen, gui_theme_t const* theme) {
    cache_key_t key;
    memset(&key, 0, sizeof(key));  // Padding too, for memcmp()
    key.pattern     = theme->background_pattern;
    key.background  = theme->palette.color_background;
    key.foreground  = theme->palette.color_foreground;
    key.accent      = theme->palette.color_highlight_primary;
    key.width       = pax_buf_get_width_raw(screen);
    key.height      = pax_buf_get_height_raw(screen);
    key.type        = pax_buf_get_type(screen);
    key.orientation = pax_buf_get_orientation(screen);
    key.reversed    = screen->reverse_endianness;
    if (cache_valid && memcmp(&key, &cache_key, sizeof(key)) == 0) {
        return true;
    }
    cache_free();
    if (pax_buf_type_info(key.type).bpp % 8 != 0 || !pax_buf_init(&cache, NULL, key.width, key.height, key.type)) {
        return false;
    }
    pax_buf_reversed(&cache, key.reversed);
    pax_buf_set_orientation(&cache, key.orientation);
    pax_background(&cache, key.background);
    if (key.pattern == GUI_BACKGROUND_GRID) {
        draw_grid(&cache, theme);
    } else if (key.pattern == GUI_BACKGROUND_CYBERDECK) {
        draw_cyberdeck(&cache, theme);
#if defined(CONFIG_BSP_TARGET_WHY2025)
    } else if (key.pattern == GUI_BACKGROUND_CIRCLES) {
        draw_front(&cache, theme);
#endif
    } else {
        draw_hexagons(&cache, theme);
    }
    pax_join();
    cache_key   = key;
    cache_valid = true;
    return true;
}

// Copies whole rows with memcpy(): pax_blit_sized() copies pixel by pixel and is about four times slower here.
static void cache_copy(pax_buf_t* screen, pax_recti rect) {
    pax_recti      raw    = pax_recti_abs(pax_orient_det_recti(screen, rect));
    size_t         pixel  = pax_buf_type_info(cache_key.type).bpp / 8;
    size_t         stride = (size_t)cache_key.width * pixel;
    uint8_t*       dst    = pax_buf_get_pixels_rw(screen);
    uint8_t const* src    = pax_buf_get_pixels(&cache);
    pax_join();
    for (int row = raw.y; row < raw.y + raw.h; row++) {
        size_t offset = row * stride + raw.x * pixel;
        memcpy(dst + offset, src + offset, raw.w * pixel);
    }
    pax_mark_dirty2(screen, raw.x, raw.y, raw.w, raw.h);
}

void gui_background_fill(pax_buf_t* buffer, gui_theme_t const* theme, float x, float y, float w, float h) {
    if (theme->background_pattern == GUI_BACKGROUND_PLAIN) {
        cache_free();
    } else if (cache_prepare(buffer, theme)) {
        pax_recti clip = pax_get_clip(buffer);
        int       x0 = fmaxf(floorf(x), clip.x), y0 = fmaxf(floorf(y), clip.y);
        int       x1 = fminf(ceilf(x + w), clip.x + clip.w), y1 = fminf(ceilf(y + h), clip.y + clip.h);
        if (x1 > x0 && y1 > y0) {
            cache_copy(buffer, (pax_recti){x0, y0, x1 - x0, y1 - y0});
        }
        return;
    }
    pax_simple_rect(buffer, theme->palette.color_background, x, y, w, h);
}
