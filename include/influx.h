#pragma once

#include <stddef.h>
#include "esp_err.h"
#include "sensor.h"

esp_err_t influx_write_batch(const sensor_sample_t *samples, size_t count);

