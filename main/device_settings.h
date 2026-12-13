#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "sdkconfig.h"

#define DEFAULT_DISPLAY_BRIGHTNESS  100
#define DEFAULT_KEYBOARD_BRIGHTNESS 100
#define DEFAULT_LED_BRIGHTNESS      100

#if defined(CONFIG_BSP_TARGET_WHY2025)
// The WHY2025 port's own repository: static files next to its web flasher on GitHub Pages
// (tools/make_webflasher.py in sebastius/why2025-tanmatsu), with every app built for this badge.
#define DEFAULT_REPO_SERVER   "https://sebastius.github.io"
#define DEFAULT_REPO_BASE_URI "/why2025-tanmatsu/firmware/repo/v1"
#else
#define DEFAULT_REPO_SERVER   "https://apps.tanmatsu.cloud"
#define DEFAULT_REPO_BASE_URI "/v1"
#endif

#if defined(CONFIG_BSP_TARGET_MCH2022)
#define DEFAULT_REPO_DOWNLOAD_ICONS 0
#else
#define DEFAULT_REPO_DOWNLOAD_ICONS 1
#endif

#define NVS_KEY_REPO_DOWNLOAD_ICONS "repo.dl_icons"

esp_err_t device_settings_apply(void);
void      device_settings_get_default_http_user_agent(char* out_value, size_t max_length);
esp_err_t device_settings_get_lora_frequency(uint32_t* out_value);
