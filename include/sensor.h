#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

typedef struct {
    int16_t temperature_tenths_c;
    uint16_t humidity_tenths_pct;
    uint16_t light_raw;
    int16_t rssi_dbm;
    uint8_t dht_age_s;
    int64_t timestamp_us;
    bool motion;
} sensor_sample_t;

esp_err_t sensor_init(void);
esp_err_t sensor_read(sensor_sample_t *sample);

