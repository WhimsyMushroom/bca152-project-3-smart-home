#pragma once

#include <stdbool.h>
#include "esp_err.h"

esp_err_t network_start(void);
bool network_is_connected(void);
int network_get_rssi_dbm(void);

