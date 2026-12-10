#pragma once

#include <stdint.h>

typedef void (*ota_status_cb_t)(const char* status_text, uint8_t progress);

void ota_update(char* ota_url, ota_status_cb_t status_cb);

// After an update the bootloader starts the new firmware once, on trial. This marks
// it as good; a restart before this call makes the bootloader go back to the
// previous firmware. Safe to call any number of times.
void ota_confirm_running_firmware(void);
