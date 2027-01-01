#include "common/display.h"
#include <stdlib.h>
#include <string.h>
#include "bsp/display.h"
#include "esp_err.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "freertos/FreeRTOS.h"
#include "hal/lcd_types.h"
#include "pax_codecs.h"
#include "pax_gfx.h"
#include "pax_types.h"
#include "sdkconfig.h"

#if defined(CONFIG_BSP_TARGET_TANMATSU) || defined(CONFIG_BSP_TARGET_ESP32_P4_FUNCTION_EV_BOARD) || \
    defined(CONFIG_BSP_TARGET_WHY2025)
#define DSI_PANEL
#endif

#ifdef DSI_PANEL
#include "esp_lcd_mipi_dsi.h"
#endif

#if defined(CONFIG_BSP_TARGET_WHY2025)
// Automatic rotation (the badge's BMI270): the menus keep drawing upright, and the whole picture is turned on its way
// to the display. The panel is square, so nothing else changes. A small task shows the last picture again, turned,
// when the badge is turned. Switched off with the setting (Settings > Rotation) or Fn + R.
#define AUTO_ROTATE
#include "driver/ppa.h"
#include "esp_cache.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
static ppa_client_handle_t rotate_ppa      = NULL;
static uint8_t*            rotate_buffer   = NULL;
static SemaphoreHandle_t   blit_mutex      = NULL;
static int                 shown_rotation  = -1;
static pax_buf_t*          last_blitted    = NULL;
#endif

static size_t                     display_h_res        = 0;
static size_t                     display_v_res        = 0;
static bsp_display_color_format_t display_color_format = 0;
static bsp_display_endianness_t   display_data_endian  = 0;
static pax_buf_t                  fb                   = {0};

#if defined(CONFIG_BSP_TARGET_KAMI)
static pax_col_t palette[] = {0xffffffff, 0xff000000, 0xffff0000};  // white, black, red
#endif

#if CONFIG_ENABLE_LAUNCHERPLUGINS
// Display framebuffer returned by `asp_disp_get_fb`.
extern uint8_t*   asp_disp_fb;
// PAX buffer returned by `asp_disp_get_pax_buf`.
extern pax_buf_t* asp_disp_pax_buf;
#endif

#ifdef AUTO_ROTATE
static void rotation_watch_task(void* arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(100));
        if (last_blitted && shown_rotation != (int)bsp_display_get_rotation()) display_blit_buffer(last_blitted);
    }
}
#endif

esp_err_t display_init(void) {
    esp_err_t res =
        bsp_display_get_parameters(&display_h_res, &display_v_res, &display_color_format, &display_data_endian);
    if (res != ESP_OK) {
        return res;
    }

    // Convert ESP-IDF color format into PAX buffer type
    pax_buf_type_t format = PAX_BUF_24_888RGB;
    switch (display_color_format) {
        case BSP_DISPLAY_COLOR_FORMAT_1_PAL:
            format = PAX_BUF_1_PAL;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_2_PAL:
            format = PAX_BUF_2_PAL;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_4_PAL:
            format = PAX_BUF_4_PAL;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_8_PAL:
            format = PAX_BUF_8_PAL;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_16_PAL:
            format = PAX_BUF_16_PAL;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_1_GREY:
            format = PAX_BUF_1_GREY;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_2_GREY:
            format = PAX_BUF_2_GREY;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_4_GREY:
            format = PAX_BUF_4_GREY;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_8_GREY:
            format = PAX_BUF_8_GREY;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_8_332RGB:
            format = PAX_BUF_8_332RGB;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_16_565RGB:
            format = PAX_BUF_16_565RGB;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_4_1111ARGB:
            format = PAX_BUF_4_1111ARGB;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_8_2222ARGB:
            format = PAX_BUF_8_2222ARGB;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_16_4444ARGB:
            format = PAX_BUF_16_4444ARGB;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_24_888RGB:
            format = PAX_BUF_24_888RGB;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_32_8888ARGB:
            format = PAX_BUF_32_8888ARGB;
            break;
        case BSP_DISPLAY_COLOR_FORMAT_18_666RGB:
        default:
            return ESP_FAIL;
    }

    // Convert BSP display rotation format into PAX orientation type
    bsp_display_rotation_t display_rotation = bsp_display_get_default_rotation();
    pax_orientation_t      orientation      = PAX_O_UPRIGHT;
    switch (display_rotation) {
        case BSP_DISPLAY_ROTATION_90:
            orientation = PAX_O_ROT_CCW;
            break;
        case BSP_DISPLAY_ROTATION_180:
            orientation = PAX_O_ROT_HALF;
            break;
        case BSP_DISPLAY_ROTATION_270:
            orientation = PAX_O_ROT_CW;
            break;
        case BSP_DISPLAY_ROTATION_0:
        default:
            orientation = PAX_O_UPRIGHT;
            break;
    }

    pax_buf_init(&fb, NULL, display_h_res, display_v_res, format);
    pax_buf_reversed(&fb, display_data_endian == BSP_DISPLAY_ENDIAN_BIG);

#if defined(CONFIG_BSP_TARGET_KAMI)
    fb.palette      = palette;
    fb.palette_size = sizeof(palette) / sizeof(pax_col_t);
#endif

    pax_buf_set_orientation(&fb, orientation);

    // E-paper displays: the menus always use partial refreshes (no flashing). Displays without
    // refresh modes report ESP_ERR_NOT_SUPPORTED, which is fine.
    bsp_display_set_refresh_mode(BSP_DISPLAY_REFRESH_MODE_PARTIAL);
#ifdef AUTO_ROTATE
    if (display_h_res == display_v_res && (display_color_format == BSP_DISPLAY_COLOR_FORMAT_16_565RGB ||
                                           display_color_format == BSP_DISPLAY_COLOR_FORMAT_24_888RGB)) {
        size_t                bpp = display_color_format == BSP_DISPLAY_COLOR_FORMAT_16_565RGB ? 2 : 3;
        ppa_client_config_t   pc  = {.oper_type = PPA_OPERATION_SRM, .max_pending_trans_num = 1};
        blit_mutex                = xSemaphoreCreateMutex();
        rotate_buffer = heap_caps_aligned_calloc(64, 1, display_h_res * display_v_res * bpp, MALLOC_CAP_SPIRAM);
        if (blit_mutex && rotate_buffer && ppa_register_client(&pc, &rotate_ppa) == ESP_OK) {
            bsp_display_set_auto_rotation(true);
            xTaskCreatePinnedToCore(rotation_watch_task, "rotation", 3072, NULL, 4, NULL, 0);
        } else {
            ESP_LOGE("display", "No memory for automatic rotation");
        }
    }
#endif

#if CONFIG_ENABLE_LAUNCHERPLUGINS
    asp_disp_fb      = pax_buf_get_pixels_rw(&fb);
    asp_disp_pax_buf = &fb;
#endif

    return ESP_OK;
}

pax_buf_t* display_get_buffer(void) {
    return &fb;
}

esp_err_t display_blit_buffer(pax_buf_t* fb) {
    pax_join();
#ifdef AUTO_ROTATE
    if (rotate_ppa) {
        xSemaphoreTake(blit_mutex, portMAX_DELAY);
        int       turn = (bsp_display_get_rotation() + 4 - bsp_display_get_default_rotation()) & 3;
        esp_err_t res;
        last_blitted   = fb;
        shown_rotation = bsp_display_get_rotation();
        if (turn == 0) {
            res = bsp_display_blit(0, 0, display_h_res, display_v_res, pax_buf_get_pixels(fb));
        } else {
            static const ppa_srm_rotation_angle_t angles[4] = {PPA_SRM_ROTATION_ANGLE_0, PPA_SRM_ROTATION_ANGLE_90,
                                                               PPA_SRM_ROTATION_ANGLE_180, PPA_SRM_ROTATION_ANGLE_270};
            bool   rgb565 = display_color_format == BSP_DISPLAY_COLOR_FORMAT_16_565RGB;
            size_t size   = display_h_res * display_v_res * (rgb565 ? 2 : 3);
            void*  pixels = (void*)pax_buf_get_pixels(fb);
            esp_cache_msync(pixels, size, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
            ppa_srm_color_mode_t  cm = rgb565 ? PPA_SRM_COLOR_MODE_RGB565 : PPA_SRM_COLOR_MODE_RGB888;
            ppa_srm_oper_config_t op = {
                .in             = {.buffer = pixels, .pic_w = display_h_res, .pic_h = display_v_res,
                                   .block_w = display_h_res, .block_h = display_v_res, .srm_cm = cm},
                .out            = {.buffer = rotate_buffer, .buffer_size = size, .pic_w = display_h_res,
                                   .pic_h = display_v_res, .srm_cm = cm},
                .rotation_angle = angles[turn],
                .scale_x        = 1.0f,
                .scale_y        = 1.0f,
                .mode           = PPA_TRANS_MODE_BLOCKING,
            };
            res = ppa_do_scale_rotate_mirror(rotate_ppa, &op);
            if (res == ESP_OK) res = bsp_display_blit(0, 0, display_h_res, display_v_res, rotate_buffer);
        }
        xSemaphoreGive(blit_mutex);
        return res;
    }
#endif
    return bsp_display_blit(0, 0, display_h_res, display_v_res, pax_buf_get_pixels(fb));
}

esp_err_t display_blit(void) {
    return display_blit_buffer(&fb);
}

bool display_is_initialized(void) {
    return pax_buf_get_width(&fb) > 0;
}

bool display_is_epaper(void) {
#if defined(CONFIG_BSP_TARGET_KAMI) || defined(CONFIG_BSP_TARGET_CDC_BADGE)
    return true;
#else
    return false;
#endif
}

static bool display_is_palette(void) {
    return display_is_initialized() && pax_buf_type_info(fb.type).fmt_type == PAX_BUF_SUBTYPE_PALETTE;
}

bool display_has_color(void) {
    if (display_is_epaper()) {
        return false;
    }
    return !display_is_initialized() || pax_buf_type_info(fb.type).fmt_type == PAX_BUF_SUBTYPE_COLOR;
}

bool display_image_init(pax_buf_t* image, int width, int height) {
    if (!display_is_palette()) {
        return pax_buf_init(image, NULL, width, height, PAX_BUF_32_8888ARGB);
    }
    if (!pax_buf_init(image, NULL, width, height, fb.type)) {
        return false;
    }
    pax_buf_set_palette_rom(image, fb.palette, fb.palette_size);
    return true;
}

bool display_image_decode_png_fd(pax_buf_t* image, FILE* fd) {
    if (!display_is_palette()) {
        return pax_decode_png_fd(image, fd, PAX_BUF_32_8888ARGB, 0);
    }
    pax_png_info_t info;
    if (!pax_info_png_fd(&info, fd) || fseek(fd, 0, SEEK_SET) != 0 ||
        !display_image_init(image, info.width, info.height)) {
        return false;
    }
    if (!pax_insert_png_fd(image, fd, 0, 0, 0)) {
        pax_buf_destroy(image);
        return false;
    }
    return true;
}

bool display_image_decode_png_buf(pax_buf_t* image, void const* png, size_t png_len) {
    if (!display_is_palette()) {
        return pax_decode_png_buf(image, png, png_len, PAX_BUF_32_8888ARGB, 0);
    }
    pax_png_info_t info;
    if (!pax_info_png_buf(&info, png, png_len) || !display_image_init(image, info.width, info.height)) {
        return false;
    }
    if (!pax_insert_png_buf(image, png, png_len, 0, 0, 0)) {
        pax_buf_destroy(image);
        return false;
    }
    return true;
}

void display_image_move_to_spiram(pax_buf_t* image) {
    if (!image->do_free) {
        return;
    }
    size_t size =
        pax_buf_calc_size_dynamic(pax_buf_get_width_raw(image), pax_buf_get_height_raw(image), pax_buf_get_type(image));
    void* mem = heap_caps_aligned_alloc(64, (size + 63) & ~(size_t)63, MALLOC_CAP_SPIRAM);
    if (mem == NULL) {
        return;
    }
    memcpy(mem, pax_buf_get_pixels(image), size);
    free(image->buf);
    image->buf = mem;
}
