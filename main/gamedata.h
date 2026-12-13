#pragma once

#include <stddef.h>
#include "cJSON.h"
#include "esp_err.h"

// progress(position, total, text): as download_callback_t
typedef void (*gamedata_progress_t)(size_t position, size_t total, const char* text);

// Downloads one package of a project's "gamedata" list ({id, url, unpack_to, ...}) to the SD card and unpacks it
// below /sd/<unpack_to>. prefix (may be NULL) goes before the progress text, e.g. "2/3".
esp_err_t gamedata_install(cJSON* package, const char* prefix, gamedata_progress_t progress);

// Unpacks a ZIP file (stored or deflated entries) below dest_dir.
esp_err_t gamedata_unzip(const char* zip_path, const char* dest_dir, gamedata_progress_t progress);
