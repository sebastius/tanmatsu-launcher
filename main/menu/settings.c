#include "settings.h"
#include <stdint.h>
#include "bsp/audio_output.h"
#include "bsp/display.h"
#include "common/device.h"
#include "common/display.h"
#include "firmware_update.h"
#include "gui_menu.h"
#include "icons.h"
#include "menu/information.h"
#include "menu/menu_helpers.h"
#include "menu/menu_repository_client.h"
#include "menu/owner.h"
#include "menu/tools.h"
#include "menu/wifi.h"
#include "menu_brightness.h"
#include "pax_types.h"
#include "settings_clock.h"
#include "settings_lora.h"
#include "settings_repository.h"
#include "settings_theme.h"

#if defined(CONFIG_BSP_TARGET_WHY2025)
#include <string.h>
#include "esp_partition.h"
#include "esp_system.h"
#include "menu/message_dialog.h"
#if CONFIG_SPIRAM_SPEED_WHY_SELECT
#include "esp_private/esp_psram_why_speed.h"
#endif
#endif

#ifdef CONFIG_ENABLE_LAUNCHERPLUGINS
#include "menu/menu_plugins.h"
#include "plugin_manager.h"
#endif

typedef enum {
    ACTION_NONE,
    ACTION_OWNER,
    ACTION_BRIGHTNESS,
    ACTION_WIFI,
    ACTION_CLOCK,
    ACTION_REPOSITORY,
    ACTION_LORA,
    ACTION_UPDATE_APPS,
    ACTION_FIRMWARE_UPDATE,
    ACTION_TOOLS,
    ACTION_INFO,
    ACTION_THEME,
    ACTION_ROTATION,
    ACTION_AUDIO,
    ACTION_PSRAM,
#ifdef CONFIG_ENABLE_LAUNCHERPLUGINS
    ACTION_PLUGINS,
#endif
} menu_home_action_t;

#if defined(CONFIG_BSP_TARGET_WHY2025)
// Automatic rotation (the BMI270): the system-wide switch. Apps follow the badge only when they ask for it, and each
// can be switched off on its own in that app; Fn + R switches this setting in any app.
static menu_t* g_rotation_menu = NULL;

static void update_rotation_menu(void) {
    menu_set_right_aligned_text(g_rotation_menu, 0, bsp_display_get_auto_rotation_setting() ? "[x]" : "[ ]");
}

static bool on_rotation_action(void* action_arg, void* user_ctx) {
    (void)action_arg;
    (void)user_ctx;
    bsp_display_set_auto_rotation_setting(!bsp_display_get_auto_rotation_setting());
    update_rotation_menu();
    return false;
}

static void menu_settings_rotation(void) {
    menu_t menu = {0};
    menu_initialize(&menu);
    menu_insert_item(&menu, "Rotate with the badge (Fn + R)", NULL, NULL, -1);
    g_rotation_menu = &menu;
    update_rotation_menu();
    menu_run_list(&menu, ((gui_element_icontext_t[]){{get_icon(ICON_IMAGE), "Rotation"}}), 1, MENU_FOOTER_BACK,
                  MENU_FOOTER_NAV_SELECT, on_rotation_action, NULL, false);
    g_rotation_menu = NULL;
}

// Audio output: the speaker, or headphones through a USB audio dongle on the bottom USB-C port (the BSP's
// badge_bsp_usb_audio.c). With USB chosen, the speaker still plays while no dongle is connected.
static menu_t* g_audio_menu = NULL;

static void update_audio_menu(void) {
    bsp_audio_output_t output = BSP_AUDIO_OUTPUT_SPEAKER;
    bsp_audio_get_output(&output);
    menu_set_right_aligned_text(g_audio_menu, 0, output == BSP_AUDIO_OUTPUT_USB ? "[x]" : "[ ]");
    menu_set_right_aligned_text(g_audio_menu, 1, bsp_audio_usb_connected() ? "connected" : "-");
}

static bool on_audio_action(void* action_arg, void* user_ctx) {
    (void)user_ctx;
    if ((int)(intptr_t)action_arg == 0) {
        bsp_audio_output_t output = BSP_AUDIO_OUTPUT_SPEAKER;
        bsp_audio_get_output(&output);
        bsp_audio_set_output(output == BSP_AUDIO_OUTPUT_USB ? BSP_AUDIO_OUTPUT_SPEAKER : BSP_AUDIO_OUTPUT_USB);
    }
    update_audio_menu();
    return false;
}

static void menu_settings_audio(void) {
    menu_t menu = {0};
    menu_initialize(&menu);
    menu_insert_item(&menu, "USB headphones (dongle on the bottom port)", NULL, (void*)0, -1);
    menu_insert_item(&menu, "USB audio device", NULL, (void*)1, -1);
    g_audio_menu = &menu;
    update_audio_menu();
    menu_run_list(&menu, ((gui_element_icontext_t[]){{get_icon(ICON_HEADPHONES), "Audio"}}), 1, MENU_FOOTER_BACK,
                  MENU_FOOTER_NAV_SELECT, on_audio_action, NULL, false);
    g_audio_menu = NULL;
}

#if CONFIG_SPIRAM_SPEED_WHY_SELECT
// PSRAM clock: 120 MHz on every module, 200 MHz only on M.2 modules with the PSRAM supply mod (pins 59 and 67 fed
// from VDDO_PSRAM instead of 3.3 V). The launcher and every app read a marker in flash at boot (our ESP-IDF patch,
// CONFIG_SPIRAM_WHY_MARKER_OFFSET, in the phy_init partition that the P4 never uses) and pick the clock from it.
static menu_t* g_psram_menu = NULL;

static const esp_partition_t* psram_marker_partition(void) {
    const esp_partition_t* part =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_PHY, NULL);
    if (part == NULL || part->address != CONFIG_SPIRAM_WHY_MARKER_OFFSET) return NULL;
    return part;
}

// The clock that the next boot will use: what the marker in flash says now.
static uint32_t psram_marker_speed(void) {
    const esp_partition_t* part = psram_marker_partition();
    uint32_t               word[4];
    if (part == NULL || esp_partition_read(part, 0, word, sizeof(word)) != ESP_OK) return 120;
    if (memcmp(word, ESP_PSRAM_WHY_MARKER_MAGIC, 8) == 0 && word[2] == 200 && word[3] == ~word[2]) return 200;
    return 120;
}

static esp_err_t psram_marker_write(uint32_t mhz) {
    const esp_partition_t* part = psram_marker_partition();
    if (part == NULL) return ESP_ERR_NOT_FOUND;
    esp_err_t res = esp_partition_erase_range(part, 0, part->erase_size);
    if (res != ESP_OK || mhz != 200) return res;  // an erased sector means 120 MHz
    uint32_t word[4];
    memcpy(word, ESP_PSRAM_WHY_MARKER_MAGIC, 8);
    word[2] = 200;
    word[3] = ~word[2];
    return esp_partition_write(part, 0, word, sizeof(word));
}

static void update_psram_menu(void) {
    uint32_t next = psram_marker_speed();
    menu_set_right_aligned_text(g_psram_menu, 0, next == 120 ? "[x]" : "[ ]");
    menu_set_right_aligned_text(g_psram_menu, 1, next == 200 ? "[x]" : "[ ]");
    menu_set_right_aligned_text(g_psram_menu, 2, esp_psram_why_speed_mhz() == 200 ? "200 MHz" : "120 MHz");
}

static bool on_psram_action(void* action_arg, void* user_ctx) {
    (void)user_ctx;
    int choice = (int)(intptr_t)action_arg;
    if (choice == 0 || choice == 1) {
        uint32_t mhz = choice == 1 ? 200 : 120;
        if (mhz != psram_marker_speed()) {
            if (psram_marker_write(mhz) != ESP_OK) {
                message_dialog(get_icon(ICON_ERROR), "PSRAM speed", "Could not write the setting to flash", "OK");
            } else if (mhz != esp_psram_why_speed_mhz()) {
                message_dialog(get_icon(ICON_INFO), "PSRAM speed",
                               mhz == 200 ? "200 MHz: only for modules with the PSRAM supply mod. On other modules "
                                            "the memory corrupts data. The badge restarts now."
                                          : "120 MHz: safe on every module. The badge restarts now.",
                               "Restart");
                esp_restart();
            }
        }
    }
    update_psram_menu();
    return false;
}

static void menu_settings_psram(void) {
    menu_t menu = {0};
    menu_initialize(&menu);
    menu_insert_item(&menu, "120 MHz (every module)", NULL, (void*)0, -1);
    menu_insert_item(&menu, "200 MHz (PSRAM supply mod only)", NULL, (void*)1, -1);
    menu_insert_item(&menu, "Running now", NULL, (void*)2, -1);
    g_psram_menu = &menu;
    update_psram_menu();
    menu_run_list(&menu, ((gui_element_icontext_t[]){{get_icon(ICON_DATABASE), "PSRAM speed"}}), 1,
                  MENU_FOOTER_BACK, MENU_FOOTER_NAV_SELECT, on_psram_action, NULL, false);
    g_psram_menu = NULL;
}
#endif
#endif

static bool on_action(void* action_arg, void* user_ctx) {
    (void)user_ctx;
    switch ((menu_home_action_t)action_arg) {
        case ACTION_OWNER:
            menu_settings_owner();
            break;
        case ACTION_BRIGHTNESS:
            menu_settings_brightness();
            break;
        case ACTION_WIFI:
            menu_settings_wifi();
            break;
        case ACTION_CLOCK:
            menu_settings_clock();
            break;
        case ACTION_REPOSITORY:
            menu_settings_repository();
            break;
        case ACTION_LORA:
            menu_settings_lora();
            break;
        case ACTION_UPDATE_APPS:
            menu_repository_update_apps();
            break;
        case ACTION_FIRMWARE_UPDATE:
            ota_update_stable();
            break;
        case ACTION_TOOLS:
            menu_tools();
            break;
        case ACTION_INFO:
            menu_information();
            break;
        case ACTION_THEME:
            menu_settings_theme();
            break;
#if defined(CONFIG_BSP_TARGET_WHY2025)
        case ACTION_ROTATION:
            menu_settings_rotation();
            break;
        case ACTION_AUDIO:
            menu_settings_audio();
            break;
#if CONFIG_SPIRAM_SPEED_WHY_SELECT
        case ACTION_PSRAM:
            menu_settings_psram();
            break;
#endif
#endif
#ifdef CONFIG_ENABLE_LAUNCHERPLUGINS
        case ACTION_PLUGINS:
            menu_plugins();
            break;
#endif
        default:
            break;
    }
    return false;
}

void menu_settings(void) {
    menu_t menu = {0};
    menu_initialize(&menu);
    menu_insert_item_icon(&menu, "Owner", NULL, (void*)ACTION_OWNER, -1, get_icon(ICON_BADGE));
    uint8_t dummy;
    if (bsp_display_get_backlight_brightness(&dummy) == ESP_OK) {
        menu_insert_item_icon(&menu, "Brightness", NULL, (void*)ACTION_BRIGHTNESS, -1, get_icon(ICON_BRIGHTNESS));
    }
    if (!display_is_epaper()) {
        menu_insert_item_icon(&menu, "Theme", NULL, (void*)ACTION_THEME, -1, get_icon(ICON_COLORS));
    }
#if defined(CONFIG_BSP_TARGET_WHY2025)
    menu_insert_item_icon(&menu, "Rotation", NULL, (void*)ACTION_ROTATION, -1, get_icon(ICON_IMAGE));
    menu_insert_item_icon(&menu, "Audio", NULL, (void*)ACTION_AUDIO, -1, get_icon(ICON_HEADPHONES));
#if CONFIG_SPIRAM_SPEED_WHY_SELECT
    menu_insert_item_icon(&menu, "PSRAM speed", NULL, (void*)ACTION_PSRAM, -1, get_icon(ICON_DATABASE));
#endif
#endif
    menu_insert_item_icon(&menu, "WiFi", NULL, (void*)ACTION_WIFI, -1, get_icon(ICON_WIFI));
    if (device_has_rtc()) {
        menu_insert_item_icon(&menu, "Clock", NULL, (void*)ACTION_CLOCK, -1, get_icon(ICON_CLOCK));
    }
    menu_insert_item_icon(&menu, "Repository", NULL, (void*)ACTION_REPOSITORY, -1, get_icon(ICON_STOREFRONT));
    if (device_has_lora()) {
        menu_insert_item_icon(&menu, "LoRa radio", NULL, (void*)ACTION_LORA, -1, get_icon(ICON_WORKSPACES));
    }
#ifdef CONFIG_ENABLE_LAUNCHERPLUGINS
    menu_insert_item_icon(&menu, "Plugins", NULL, (void*)ACTION_PLUGINS, -1, get_icon(ICON_EXTENSION));
#endif
    menu_insert_item_icon(&menu, "Tools", NULL, (void*)ACTION_TOOLS, -1, get_icon(ICON_SETTINGS));
    menu_insert_item_icon(&menu, "Info", NULL, (void*)ACTION_INFO, -1, get_icon(ICON_INFO));
    menu_insert_item_icon(&menu, "Update apps", NULL, (void*)ACTION_UPDATE_APPS, -1, get_icon(ICON_DOWNLOADING));
    menu_insert_item_icon(&menu, "Update firmware", NULL, (void*)ACTION_FIRMWARE_UPDATE, -1,
                          get_icon(ICON_SYSTEM_UPDATE));

    menu_run_grid(&menu, ((gui_element_icontext_t[]){{get_icon(ICON_SETTINGS), "Settings"}}), 1, MENU_FOOTER_BACK,
                  MENU_FOOTER_NAV_SELECT, on_action, NULL, true);
}
