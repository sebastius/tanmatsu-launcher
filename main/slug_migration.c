#include "slug_migration.h"
#include <stdio.h>
#include "app_favorite.h"
#include "appfs.h"
#include "esp_log.h"
#include "filesystem_utils.h"

static const char* TAG = "slug_migration";

static const char* const renames[][2] = {
    {"nl.why2025.sshterm", "com.github.sebastius.sshterm"},
    {"nl.why2025.comicchat", "com.github.sebastius.comicchat"},
    {"nl.why2025.fahrplan", "com.github.sebastius.fahrplan"},
    {"nl.why2025.weather", "com.github.sebastius.weather"},
    {"nl.why2025.badgeflasher", "com.github.sebastius.badgeflasher"},
};
#define RENAMES (sizeof(renames) / sizeof(renames[0]))

void slug_migration_folders(const char* base) {
    for (size_t i = 0; i < RENAMES; i++) {
        char from[128], to[128];
        snprintf(from, sizeof(from), "%s/%s", base, renames[i][0]);
        snprintf(to, sizeof(to), "%s/%s", base, renames[i][1]);
        if (!fs_utils_is_directory(from)) continue;
        if (fs_utils_exists(to)) {
            ESP_LOGI(TAG, "%s: the new folder exists, removing the old one", from);
            fs_utils_remove(from);
        } else if (rename(from, to) == 0) {
            ESP_LOGI(TAG, "%s -> %s", from, to);
        } else {
            ESP_LOGW(TAG, "failed to rename %s", from);
        }
    }
}

void slug_migration_internal(void) {
    for (size_t i = 0; i < RENAMES; i++) {
        const char* from = renames[i][0];
        const char* to   = renames[i][1];
        if (appfsExists(from)) {
            esp_err_t res = appfsExists(to) ? appfsDeleteFile(from) : appfsRename(from, to);
            ESP_LOGI(TAG, "AppFS %s -> %s: %s", from, to, esp_err_to_name(res));
        }
        if (app_favorite_get(from)) {
            app_favorite_set(to, true);
            app_favorite_set(from, false);
        }
    }
    slug_migration_folders("/int/apps");
}
