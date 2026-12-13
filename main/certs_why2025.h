#pragma once

#include "esp_err.h"

// Adds github.com's root certificates to the global CA store (after initialize_custom_ca_store).
esp_err_t why2025_add_ca_certificates(void);
