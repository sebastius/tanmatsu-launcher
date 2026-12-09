// WHY2025 badge: the BME690 read every 10 s by a background task, shown in the status bar.
// Settings shared with the Weather station app (NVS namespace "weather"):
//   toffset  temperature offset in tenths of a degree (the badge warms the sensor)
//   gasbase690  gas resistance baseline in ohm, for the air quality estimate (gasbase: from the BME680
//               formulas that did not fit this sensor, no longer used)
#include "env_sensor.h"
#include <math.h>
#include <stdio.h>
#include "bme.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"

static const char* TAG = "env_sensor";

#define INTERVAL_MS 10000
#define BURN_IN     30  // readings (5 minutes) before a new gas baseline is known

static char          text[64];
static volatile bool have_text;

static float sat_vapour(float t) { return 6.112f * expf(17.62f * t / (243.12f + t)); }

static int32_t nvs_get(const char* key, int32_t def) {
    nvs_handle_t h;
    int32_t      v = def;
    if (nvs_open("weather", NVS_READONLY, &h) == ESP_OK) {
        nvs_get_i32(h, key, &v);
        nvs_close(h);
    }
    return v;
}

static void nvs_put(const char* key, int32_t v) {
    nvs_handle_t h;
    if (nvs_open("weather", NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_i32(h, key, v);
    nvs_commit(h);
    nvs_close(h);
}

static void env_task(void* arg) {
    if (bme_init() != ESP_OK) {
        ESP_LOGW(TAG, "no BME68x/69x sensor");
        vTaskDelete(NULL);
        return;
    }
    float baseline = nvs_get("gasbase690", 0) / 1000.0f;  // kOhm
    float saved    = baseline, burn_sum = 0;
    int   burn_n = 0, readings = 0;
    for (;;) {
        bme_reading_t r;
        if (bme_measure(&r) == ESP_OK) {
            readings++;
            float off = nvs_get("toffset", 0) / 10.0f;
            float t   = r.temperature + off;
            float h   = r.humidity * sat_vapour(r.temperature) / sat_vapour(t);
            h         = h < 0 ? 0 : h > 100 ? 100 : h;

            char aq[12] = "AQ --";
            if (r.gas_valid) {
                if (baseline <= 0) {
                    if (readings > BURN_IN - 10) {  // the last 10 readings of the burn-in
                        burn_sum += r.gas;
                        burn_n++;
                    }
                    if (readings >= BURN_IN) baseline = burn_sum / burn_n;
                }
                if (baseline > 0) {
                    if (r.gas > baseline) baseline = r.gas;
                    float d         = h - 40.0f;
                    float hum_score = d > 0 ? (60.0f - d) / 60.0f * 25.0f : (40.0f + d) / 40.0f * 25.0f;
                    float score     = r.gas / baseline * 75.0f + (hum_score > 0 ? hum_score : 0);
                    snprintf(aq, sizeof(aq), "AQ %.0f", score);
                    // keep the baseline for the next start (and for the app), not on every small change
                    if (fabsf(baseline - saved) > saved * 0.05f) {
                        saved = baseline;
                        nvs_put("gasbase690", (int32_t)(baseline * 1000));
                    }
                }
            }
            snprintf(text, sizeof(text), "%.1f°C  %.0f%%  %.0f hPa  %s", t, h, r.pressure, aq);
            if (!have_text) ESP_LOGI(TAG, "%s: %s", bme_name(), text);
            have_text = true;
        }
        vTaskDelay(pdMS_TO_TICKS(INTERVAL_MS));
    }
}

void env_sensor_start(void) { xTaskCreate(env_task, "env_sensor", 4096, NULL, 3, NULL); }

const char* env_sensor_text(void) { return have_text ? text : NULL; }
