#pragma once
// WHY2025 badge: the BME680 environment sensor, read in the background for the status bar.
#include <stdbool.h>

void env_sensor_start(void);
// "21.4°C  45%  1013 hPa  AQ 87", or NULL when there is no reading (yet).
const char* env_sensor_text(void);
