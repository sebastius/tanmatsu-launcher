#include "menu_repository_client_project.h"
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/_intsup.h>
#include "app_management.h"
#include "app_metadata_parser.h"
#include "appfs.h"
#include "bsp/device.h"
#include "bsp/input.h"
#include "bsp/storage.h"
#include "cJSON.h"
#include "common/display.h"
#include "common/theme.h"
#include "device_settings.h"
#include "esp_log.h"
#include "gui_elements.h"
#include "gui_style.h"
#include "icons.h"
#include "menu/menu_helpers.h"
#include "menu/message_dialog.h"
#include "menu/screen_run.h"
#include "nvs_settings.h"
#include "pax_fonts.h"
#include "pax_gfx.h"
#include "pax_text.h"
#include "pax_types.h"
#include "repository_client.h"
#include "sdkconfig.h"
#if defined(CONFIG_BSP_TARGET_WHY2025)
#include "filesystem_utils.h"
#include "gamedata.h"
#endif

#if defined(CONFIG_BSP_TARGET_TANMATSU)
#include "dsi_panel_nicolaielectronics_st7701.h"
#endif

static const char* TAG = "Repository client: project";

// The screen's results (the rows, in this order)
typedef enum {
    ACTION_INSTALL_SD = 0,
    ACTION_INSTALL,
    ACTION_GAMEDATA,  // WHY2025: the game data packages the repository lists next to some games
} menu_repository_client_project_action_t;

typedef struct {
    bool external_only;
    bool external_preferred;
    bool internal_only;
    bool internal_preferred;
    bool sd_present;
    bool internal_disabled;
    bool sd_disabled;
    bool default_internal;
    bool sd_required_warning;
    bool not_compatible;
} install_constraints_t;

static bool get_bool_field(cJSON* obj, const char* name) {
    cJSON* item = cJSON_GetObjectItem(obj, name);
    if (item == NULL || !cJSON_IsBool(item)) {
        return false;
    }
    return cJSON_IsTrue(item);
}

// Locate the application[] entry whose targets[] contains the current device name.
// Per metadata.json schema, per-target properties (type, interpreter, external_only,
// external_preferred, internal_only, internal_preferred, ...) live inside this entry,
// not at the top level. Returns NULL if no matching entry is found.
static cJSON* find_application_for_device(cJSON* project) {
    cJSON* applications = cJSON_GetObjectItem(project, "application");
    if (applications == NULL || !cJSON_IsArray(applications)) {
        return NULL;
    }

    char device_name[32] = {0};
    bsp_device_get_name(device_name, sizeof(device_name));
    size_t device_name_len = strlen(device_name);

    cJSON* application = NULL;
    cJSON_ArrayForEach(application, applications) {
        cJSON* targets = cJSON_GetObjectItem(application, "targets");
        if (targets == NULL || !cJSON_IsArray(targets)) {
            continue;
        }
        cJSON* target = NULL;
        cJSON_ArrayForEach(target, targets) {
            if (target != NULL && cJSON_IsString(target) && strlen(target->valuestring) == device_name_len &&
                strncasecmp(target->valuestring, device_name, device_name_len) == 0) {
                return application;
            }
        }
    }
    return NULL;
}

// On Tanmatsu devices with the variant 2 display panel, appfs apps built against an older BSP
// (bsp_version < 2, or absent) are not guaranteed to be compatible. Checked only for "appfs" type
// entries since that's the only executable type affected by this ABI boundary.
static bool appfs_app_incompatible_with_display(cJSON* application) {
#if defined(CONFIG_BSP_TARGET_TANMATSU)
    if (application == NULL || !st7701_is_display_variant_2()) {
        return false;
    }
    cJSON* type_obj = cJSON_GetObjectItem(application, "type");
    if (type_obj == NULL || !cJSON_IsString(type_obj) || strcmp(type_obj->valuestring, "appfs") != 0) {
        return false;
    }
    cJSON* bsp_version_obj = cJSON_GetObjectItem(application, "bsp_version");
    int    bsp_version = (bsp_version_obj != NULL && cJSON_IsNumber(bsp_version_obj)) ? bsp_version_obj->valueint : 0;
    return bsp_version < 2;
#else
    (void)application;
    return false;
#endif
}

static void resolve_constraints(cJSON* project, install_constraints_t* out) {
    cJSON* application      = find_application_for_device(project);
    cJSON* source           = application != NULL ? application : project;
    out->external_only      = get_bool_field(source, "external_only");
    out->external_preferred = get_bool_field(source, "external_preferred");
    out->internal_only      = get_bool_field(source, "internal_only");
    out->internal_preferred = get_bool_field(source, "internal_preferred");
    out->sd_present         = (bsp_storage_get_status(BSP_STORAGE_TYPE_SDCARD) == BSP_STORAGE_STATUS_MOUNTED);
    out->not_compatible     = appfs_app_incompatible_with_display(application);

    // If both *_only flags are set the metadata is contradictory; let internal_only win
    // because the device always has internal storage but may not have an SD card inserted.
    out->internal_disabled = out->external_only && !out->internal_only;
    out->sd_disabled       = out->internal_only || !out->sd_present;

    if (out->not_compatible) {
        out->internal_disabled = true;
        out->sd_disabled       = true;
    }

    bool prefer_internal;
    if (out->internal_preferred && out->external_preferred) {
        prefer_internal = true;
    } else if (out->internal_preferred) {
        prefer_internal = true;
    } else if (out->external_preferred) {
        prefer_internal = false;
    } else {
        prefer_internal = true;
    }
    if (out->internal_disabled) {
        prefer_internal = false;
    } else if (out->sd_disabled) {
        prefer_internal = true;
    }
    out->default_internal = prefer_internal;

    out->sd_required_warning = out->external_only && !out->sd_present;
}

// Font size and line pitch of the project's details: the menu font at its own size
#define DETAILS_FONT_SIZE ((int)get_theme()->menu.text_font->default_size)

typedef struct {
    cJSON*                       project;
    const install_constraints_t* constraints;
} details_screen_t;

static size_t details_line_count(const install_constraints_t* constraints) {
    return (constraints->not_compatible || constraints->sd_required_warning) ? 6 : 5;
}

// The project's details, above the install locations, in the lines that fit (the reason a location can't be used is
// also shown on its row)
static void on_draw(gui_screen_t* screen, pax_buf_t* buffer, bool full) {
    if (!full) {
        return;
    }
    details_screen_t*            state       = screen->user_ctx;
    const install_constraints_t* constraints = state->constraints;
    gui_theme_t*                 theme       = get_theme();
    pax_vec2_t                   position    = menu_calc_position(buffer, theme);

    cJSON* name_obj         = cJSON_GetObjectItem(state->project, "name");
    cJSON* description_obj  = cJSON_GetObjectItem(state->project, "description");
    cJSON* version_obj      = cJSON_GetObjectItem(state->project, "version");
    cJSON* author_obj       = cJSON_GetObjectItem(state->project, "author");
    cJSON* license_type_obj = cJSON_GetObjectItem(state->project, "license_type");

    char lines[6][256];
    snprintf(lines[0], sizeof(lines[0]), "Name: %s", name_obj ? name_obj->valuestring : "Unknown");
    snprintf(lines[1], sizeof(lines[1]), "Description: %s", description_obj ? description_obj->valuestring : "Unknown");
    snprintf(lines[2], sizeof(lines[2]), "Version: %s", version_obj ? version_obj->valuestring : "Unknown");
    snprintf(lines[3], sizeof(lines[3]), "Author: %s", author_obj ? author_obj->valuestring : "Unknown");
    snprintf(lines[4], sizeof(lines[4]), "License: %s", license_type_obj ? license_type_obj->valuestring : "Unknown");
    snprintf(lines[5], sizeof(lines[5]), "%s",
             constraints->not_compatible ? "Not compatible with this device" : "SD card is required for installation");

    size_t count = details_line_count(constraints);
    size_t fits  = screen->reserve_top / DETAILS_FONT_SIZE;
    for (size_t i = 0; i < count && i < fits; i++) {
        pax_col_t color = i == 5 ? 0xFFFF0000 : theme->palette.color_foreground;
        pax_draw_text(buffer, color, theme->menu.text_font, DETAILS_FONT_SIZE, position.x0,
                      position.y0 + DETAILS_FONT_SIZE * i, lines[i]);
    }
}

static gui_screen_input_t on_input(gui_screen_t* screen, bsp_input_event_t const* event) {
    if (event->type != INPUT_EVENT_TYPE_NAVIGATION || !event->args_navigation.state) {
        return GUI_SCREEN_INPUT_PASS;
    }
    switch (event->args_navigation.key) {
        case BSP_INPUT_NAVIGATION_KEY_ESC:
        case BSP_INPUT_NAVIGATION_KEY_GAMEPAD_B:
            gui_screen_exit(screen, GUI_SCREEN_RESULT_BACK);
            return GUI_SCREEN_INPUT_HANDLED;
        case BSP_INPUT_NAVIGATION_KEY_RETURN:
        case BSP_INPUT_NAVIGATION_KEY_GAMEPAD_A:
        case BSP_INPUT_NAVIGATION_KEY_JOYSTICK_PRESS:
            gui_screen_exit(screen, (int)pgui_get_selection(screen->root));
            return GUI_SCREEN_INPUT_HANDLED;
        default:
            return GUI_SCREEN_INPUT_PASS;
    }
}

static void download_callback(size_t download_position, size_t file_size, const char* status_text) {
    if (file_size == 0) {
        ESP_LOGD(TAG, "Download callback called with file_size == 0");
        return;
    }
    uint8_t        percentage      = 100 * download_position / file_size;
    static uint8_t last_percentage = 0;
    if (percentage == last_percentage) {
        return;  // No change, no need to update
    }
    last_percentage = percentage;
    char text[64];
    snprintf(text, sizeof(text), "%s (%u%%)", status_text ? status_text : "Downloading", percentage);
    progress_dialog(get_icon(ICON_DOWNLOADING), "Downloading", text, percentage, true);
};

// Find the interpreter slug for the current device from project metadata.
// Returns NULL if the app is not a script type or has no interpreter.
// The returned string points into the cJSON tree — do not free.
#if defined(CONFIG_BSP_TARGET_WHY2025)
// ---- Game data (WHY2025) ---------------------------------------------------------------------------------------------
// The WHY2025 repository lists game data next to some games ("gamedata", see gamedata.c): a list of the packages with
// ticks, Return ticks, F4 downloads the ticked ones to the SD card in a row.

static bool has_gamedata(cJSON* project) {
    cJSON* list = cJSON_GetObjectItem(project, "gamedata");
    return cJSON_IsArray(list) && cJSON_GetArraySize(list) > 0;
}

#define GAMEDATA_MAX 24

typedef struct {
    cJSON*                 pkg[GAMEDATA_MAX];
    bool                   ticked[GAMEDATA_MAX];
    bool                   on_card[GAMEDATA_MAX];
    int                    count;
    char                   summary[48];
    gui_element_icontext_t footer_left[3];
} gamedata_list_t;

// The folder a package fills, below /sd: "folder" for game data, else "unpack_to" (e.g. scummvm/engines/)
static const char* gamedata_folder(cJSON* pkg) {
    cJSON* folder = cJSON_GetObjectItem(pkg, "folder");
    if (cJSON_IsString(folder)) return folder->valuestring;
    cJSON* to = cJSON_GetObjectItem(pkg, "unpack_to");
    return cJSON_IsString(to) ? to->valuestring : "";
}

static double gamedata_mb(cJSON* pkg) {
    cJSON* size = cJSON_GetObjectItem(pkg, "size");
    return cJSON_IsNumber(size) ? size->valuedouble / 1048576.0 : 0.0;
}

static void gamedata_update(gamedata_list_t* list, pgui_elem_t* root) {
    int    n  = 0;
    double mb = 0;
    for (int i = 0; i < list->count; i++) {
        if (list->ticked[i]) {
            n++;
            mb += gamedata_mb(list->pkg[i]);
        }
        pgui_elem_t* item = pgui_child_get(root, i);
        if (item != NULL) {
            gui_item_set_right_text(item, list->ticked[i] ? "[x]" : (list->on_card[i] ? "on card [ ]" : "[ ]"));
        }
    }
    snprintf(list->summary, sizeof(list->summary), "Download %d (%.0f MB)", n, mb);
}

static void gamedata_download(const gamedata_list_t* list) {
    int total = 0, done = 0, failed = 0;
    for (int i = 0; i < list->count; i++) total += list->ticked[i];
    char failures[160] = "";
    for (int i = 0; i < list->count; i++) {
        if (!list->ticked[i]) continue;
        done++;
        char prefix[16];
        snprintf(prefix, sizeof(prefix), "%d/%d", done, total);
        busy_dialog(get_icon(ICON_DOWNLOADING), "Game data", "Downloading...", true);
        if (gamedata_install(list->pkg[i], prefix, download_callback) != ESP_OK) {
            failed++;
            cJSON* id = cJSON_GetObjectItem(list->pkg[i], "id");
            size_t l  = strlen(failures);
            snprintf(failures + l, sizeof(failures) - l, "%s%s", l ? ", " : "",
                     cJSON_IsString(id) ? id->valuestring : "?");
        }
    }
    char msg[256];
    if (failed == 0) {
        snprintf(msg, sizeof(msg), "%d package%s installed on the SD card.", total, total == 1 ? "" : "s");
        message_dialog(get_icon(ICON_STOREFRONT), "Game data", msg, "OK");
    } else {
        snprintf(msg, sizeof(msg), "%d of %d failed: %s. Check WiFi and free space on the card.", failed, total,
                 failures);
        message_dialog(get_icon(ICON_ERROR), "Game data", msg, "OK");
    }
}

#define GAMEDATA_RESULT_DOWNLOAD 1

static gui_screen_input_t gamedata_on_input(gui_screen_t* screen, bsp_input_event_t const* event) {
    gamedata_list_t* list = screen->user_ctx;
    if (event->type != INPUT_EVENT_TYPE_NAVIGATION || !event->args_navigation.state) {
        return GUI_SCREEN_INPUT_PASS;
    }
    switch (event->args_navigation.key) {
        case BSP_INPUT_NAVIGATION_KEY_RETURN:
        case BSP_INPUT_NAVIGATION_KEY_GAMEPAD_A:
        case BSP_INPUT_NAVIGATION_KEY_JOYSTICK_PRESS: {
            ptrdiff_t i = pgui_get_selection(screen->root);
            if (i >= 0 && i < list->count) {
                list->ticked[i] = !list->ticked[i];
                gamedata_update(list, screen->root);
            }
            return GUI_SCREEN_INPUT_REDRAW;  // The footer's total changed
        }
        case BSP_INPUT_NAVIGATION_KEY_F4:
        case BSP_INPUT_NAVIGATION_KEY_START:
            for (int i = 0; i < list->count; i++) {
                if (list->ticked[i]) {
                    gui_screen_exit(screen, GAMEDATA_RESULT_DOWNLOAD);
                    break;
                }
            }
            return GUI_SCREEN_INPUT_HANDLED;
        default:
            return GUI_SCREEN_INPUT_PASS;
    }
}

static void offer_gamedata(cJSON* project, bool sd_present) {
    cJSON* packages = cJSON_GetObjectItem(project, "gamedata");
    if (!cJSON_IsArray(packages)) return;
    if (!sd_present) {
        message_dialog(get_icon(ICON_ERROR), "Game data", "Insert an SD card: game data goes there.", "OK");
        return;
    }
    gamedata_list_t* list = calloc(1, sizeof(gamedata_list_t));
    pgui_elem_t*     root = gui_list_new();
    if (list == NULL || root == NULL) {
        free(list);
        if (root != NULL) pgui_delete_recursive(root);
        return;
    }
    cJSON* pkg = NULL;
    cJSON_ArrayForEach(pkg, packages) {
        if (list->count == GAMEDATA_MAX) break;
        int    i = list->count++;
        char   path[160];
        cJSON* title = cJSON_GetObjectItem(pkg, "title");
        cJSON* req   = cJSON_GetObjectItem(pkg, "required");
        snprintf(path, sizeof(path), "/sd/%s", gamedata_folder(pkg));
        size_t pl = strlen(path);
        if (pl > 4 && path[pl - 1] == '/') path[pl - 1] = 0;
        list->pkg[i]     = pkg;
        list->on_card[i] = fs_utils_exists(path);
        list->ticked[i]  = cJSON_IsTrue(req) && !list->on_card[i];  // What the app needs, if missing
        char label[128];
        snprintf(label, sizeof(label), "%s (%.1f MB)", cJSON_IsString(title) ? title->valuestring : "Game data",
                 gamedata_mb(pkg));
        pgui_elem_t* item = gui_list_item_new(label, NULL);
        if (item != NULL) pgui_child_append(root, item);
    }
    gamedata_update(list, root);
    gui_container_select(root, 0);
    list->footer_left[0] = (gui_element_icontext_t){get_icon(ICON_ESC), "/"};
    list->footer_left[1] = (gui_element_icontext_t){get_icon(ICON_F1), "Back"};
    list->footer_left[2] = (gui_element_icontext_t){get_icon(ICON_F4), list->summary};
    static gui_element_icontext_t footer_right[] = {{NULL, "↑ / ↓ | ⏎ Tick"}};
    gui_screen_t screen = {
        .root               = root,
        .header             = ((gui_element_icontext_t[]){{get_icon(ICON_DOWNLOADING), "Game data"}}),
        .header_count       = 1,
        .footer_left        = list->footer_left,
        .footer_left_count  = 3,
        .footer_right       = footer_right,
        .footer_right_count = 1,
        .home_is_back       = true,
        .on_input           = gamedata_on_input,
        .user_ctx           = list,
    };
    int result = gui_screen_run(&screen);
    pgui_delete_recursive(root);
    if (result == GAMEDATA_RESULT_DOWNLOAD) {
        gamedata_download(list);
    }
    free(list);
}
#endif

static const char* find_interpreter_slug(cJSON* project) {
    cJSON* application = find_application_for_device(project);
    if (application == NULL) {
        return NULL;
    }
    cJSON* type_obj = cJSON_GetObjectItem(application, "type");
    if (type_obj == NULL || !cJSON_IsString(type_obj) || strcmp(type_obj->valuestring, "script") != 0) {
        return NULL;
    }
    cJSON* interp_obj = cJSON_GetObjectItem(application, "interpreter");
    if (interp_obj == NULL || !cJSON_IsString(interp_obj)) {
        return NULL;
    }
    return interp_obj->valuestring;
}

// Check if interpreter is already available (in appfs or install dirs)
static bool interpreter_available(const char* interpreter_slug) {
    if (appfsExists(interpreter_slug)) {
        return true;
    }
    return app_mgmt_has_binary_in_install_dir(interpreter_slug);
}

static const char* menu_repository_client_project_impl(cJSON* wrapper, bool is_plugin, bool is_interpreter_install);

// Prompt user to install the interpreter using the standard project install dialog.
// Must be called at a shallow stack depth — see the header comment for why.
void menu_repository_client_prompt_install_interpreter(const char* interpreter_slug) {
    char msg[128];
    snprintf(msg, sizeof(msg), "This app requires interpreter '%s'.\nInstall it?", interpreter_slug);
    message_dialog_return_type_t result = adv_dialog_yes_no(get_icon(ICON_HELP), "Interpreter needed", msg);
    if (result != MSG_DIALOG_RETURN_OK) {
        return;
    }

    // Fetch interpreter project metadata from repo
    char server[128] = {0};
    nvs_settings_get_repo_server(server, sizeof(server), DEFAULT_REPO_SERVER);

    busy_dialog(get_icon(ICON_STOREFRONT), "Repository", "Loading interpreter info...", true);
    repository_json_data_t interp_data = {0};
    if (!load_project(server, &interp_data, interpreter_slug)) {
        message_dialog(get_icon(ICON_ERROR), "Repository",
                       "Interpreter not found in repository.\nYou may need to install it manually.", "OK");
        return;
    }

    // Build a wrapper object like the project list entries have: {"slug": "...", "project": {...}}
    cJSON* wrapper = cJSON_CreateObject();
    cJSON_AddStringToObject(wrapper, "slug", interpreter_slug);
    cJSON_AddItemToObject(wrapper, "project", cJSON_Duplicate(interp_data.json, true));
    free_repository_data_json(&interp_data);

    // Marked as an interpreter install so this can't itself report (and have the caller chain
    // into) another interpreter prompt: metadata that forms a cycle (an interpreter that lists
    // itself, or two interpreters requiring each other) would otherwise chain indefinitely.
    menu_repository_client_project_impl(wrapper, false, true);
    cJSON_Delete(wrapper);
}

// out_interpreter_slug, if non-NULL, is set to the interpreter slug needed by the just-installed
// project (points into `wrapper`'s cJSON tree — valid as long as the caller holds `wrapper`).
// Installing it is deliberately left to the caller rather than done here: doing it here would
// nest a second full install (with its own HTTPS/TLS handshake) inside this call's still-live
// stack frame, which is exactly what caused a stack overflow in practice (see header comment).
static bool execute_action(menu_repository_client_project_action_t action, cJSON* wrapper, bool is_plugin,
                           bool is_interpreter_install, const install_constraints_t* constraints,
                           const char** out_interpreter_slug) {
    char server[128] = {0};
    nvs_settings_get_repo_server(server, sizeof(server), DEFAULT_REPO_SERVER);

    cJSON* slug_obj = cJSON_GetObjectItem(wrapper, "slug");
    cJSON* project  = cJSON_GetObjectItem(wrapper, "project");

    if (constraints != NULL && constraints->not_compatible) {
        message_dialog(get_icon(ICON_ERROR), "Repository", "Not compatible with this device.", "OK");
        return false;
    }

    app_mgmt_location_t location;
    const char*         loc_text;
    switch (action) {
        case ACTION_INSTALL:
            if (constraints != NULL && constraints->internal_disabled) {
                message_dialog(get_icon(ICON_ERROR), "Repository", "This app must be installed on the SD card.", "OK");
                return false;
            }
            location = is_plugin ? APP_MGMT_LOCATION_INTERNAL_PLUGINS : APP_MGMT_LOCATION_INTERNAL;
            loc_text = "internal memory";
            break;
        case ACTION_INSTALL_SD:
            if (constraints != NULL && constraints->sd_disabled) {
                const char* msg = constraints->internal_only ? "This app must be installed on internal memory."
                                                             : "Insert an SD card to install here.";
                message_dialog(get_icon(ICON_ERROR), "Repository", msg, "OK");
                return false;
            }
            location = is_plugin ? APP_MGMT_LOCATION_SD_PLUGINS : APP_MGMT_LOCATION_SD;
            loc_text = "SD card";
            break;
        default:
            return false;
    }

    const char* item_type = is_plugin ? "Plugin" : "App";

    char busy_msg[64];
    snprintf(busy_msg, sizeof(busy_msg), "Installing on %s...", loc_text);
    busy_dialog(get_icon(ICON_STOREFRONT), "Repository", busy_msg, true);

    esp_err_t res = app_mgmt_install(server, slug_obj->valuestring, location, download_callback);
    if (res != ESP_OK) {
        const char* err_msg = "Installation failed";
        if (res == ESP_ERR_NO_MEM) {
            err_msg = "Installation failed: AppFS full";
        }
        message_dialog(get_icon(ICON_ERROR), "Repository", err_msg, "OK");
        return false;
    }

    char success_msg[64];
    snprintf(success_msg, sizeof(success_msg), "%s successfully installed", item_type);
    message_dialog(get_icon(ICON_STOREFRONT), "Repository", success_msg, "OK");

    // Check if this is a script app that needs an interpreter (not applicable for plugins, and
    // not while we're already installing an interpreter on behalf of another app). Reported to
    // the caller rather than acted on here — see the comment above this function.
    if (out_interpreter_slug != NULL && !is_plugin && !is_interpreter_install && project != NULL) {
        const char* interpreter_slug = find_interpreter_slug(project);
        if (interpreter_slug != NULL && !interpreter_available(interpreter_slug)) {
            *out_interpreter_slug = interpreter_slug;
        }
    }

    return true;
}

static const char* menu_repository_client_project_impl(cJSON* wrapper, bool is_plugin, bool is_interpreter_install) {
    busy_dialog(get_icon(ICON_STOREFRONT), "Repository", "Rendering project...", true);

    cJSON* project = cJSON_GetObjectItem(wrapper, "project");
    if (project == NULL) {
        ESP_LOGE(TAG, "Project object is NULL");
        return NULL;
    }

    install_constraints_t constraints = {0};
    resolve_constraints(project, &constraints);

#if defined(GAMEPAD_UI)
    static gui_element_icontext_t footer_left[]  = {{NULL, MCH2022_SYM_B " Back"}};
    static gui_element_icontext_t footer_right[] = {{NULL, MCH2022_SYM_A " Install"}};
#else
    gui_element_icontext_t        footer_left[]  = {{get_icon(ICON_ESC), "/"}, {get_icon(ICON_F1), "Back"}};
    static gui_element_icontext_t footer_right[] = {{NULL, "↑ / ↓ | ⏎ Install"}};
#endif

    // The details take the lines that fit above the two install locations
    gui_theme_t* theme       = get_theme();
    pax_vec2_t   area        = menu_calc_position(display_get_buffer(), theme);
#if defined(CONFIG_BSP_TARGET_WHY2025)
    int list_height = (has_gamedata(project) ? 3 : 2) * theme->menu.list_entry_height;  // And the game data row
#else
    int list_height = 2 * theme->menu.list_entry_height;
#endif
    int          available   = (int)(area.y1 - area.y0) - list_height;
    int          lines       = (int)details_line_count(&constraints);
    int          reserve_top = (lines * DETAILS_FONT_SIZE) + (DETAILS_FONT_SIZE / 2);
    if (reserve_top > available) {
        reserve_top = available > 0 ? (available / DETAILS_FONT_SIZE) * DETAILS_FONT_SIZE : 0;
    }

    size_t position = constraints.default_internal ? ACTION_INSTALL : ACTION_INSTALL_SD;
    while (true) {
        const char* sd_reason       = NULL;
        const char* internal_reason = NULL;
        if (constraints.not_compatible) {
            sd_reason       = "Not compatible";
            internal_reason = "Not compatible";
        } else {
            if (constraints.sd_disabled) {
                sd_reason = constraints.internal_only ? "Internal only" : "No SD card";
            }
            if (constraints.internal_disabled) {
                internal_reason = "SD card only";
            }
        }
        pgui_elem_t* list          = gui_list_new();
        pgui_elem_t* sd_item       = gui_list_item_new("SD card", NULL);
        pgui_elem_t* internal_item = gui_list_item_new("Internal memory", NULL);
        gui_item_set_right_text(sd_item, sd_reason);
        gui_item_set_right_text(internal_item, internal_reason);
        pgui_child_append(list, sd_item);
        pgui_child_append(list, internal_item);
#if defined(CONFIG_BSP_TARGET_WHY2025)
        if (has_gamedata(project)) {
            pgui_elem_t* gamedata_item = gui_list_item_new("Game data", NULL);
            gui_item_set_right_text(gamedata_item, "on the SD card");
            pgui_child_append(list, gamedata_item);
        }
#endif
        gui_container_select(list, position);

        details_screen_t state  = {.project = project, .constraints = &constraints};
        gui_screen_t     screen = {
                .root               = list,
                .header             = ((gui_element_icontext_t[]){{get_icon(ICON_STOREFRONT), "Repository"}}),
                .header_count       = 1,
                .footer_left        = footer_left,
                .footer_left_count  = sizeof(footer_left) / sizeof(footer_left[0]),
                .footer_right       = footer_right,
                .footer_right_count = sizeof(footer_right) / sizeof(footer_right[0]),
                .home_is_back       = true,
                .reserve_top        = reserve_top,
                .on_input           = on_input,
                .on_draw            = on_draw,
                .user_ctx           = &state,
        };
        int result = gui_screen_run(&screen);
        position   = pgui_get_selection(list);
        pgui_delete_recursive(list);
        if (result == GUI_SCREEN_RESULT_BACK) {
            return NULL;
        }

#if defined(CONFIG_BSP_TARGET_WHY2025)
        if (result == ACTION_GAMEDATA) {
            offer_gamedata(project, constraints.sd_present);
            continue;
        }
#endif
        // Installing happens here, after the screen loop has returned (see menu_repository_client_project.h)
        const char* needed_interpreter = NULL;
        if (execute_action((menu_repository_client_project_action_t)result, wrapper, is_plugin, is_interpreter_install,
                           &constraints, &needed_interpreter)) {
            return needed_interpreter;
        }
    }
}

const char* menu_repository_client_project(cJSON* wrapper, bool is_plugin) {
    return menu_repository_client_project_impl(wrapper, is_plugin, false);
}
