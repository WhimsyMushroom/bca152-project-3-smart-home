#pragma once

#include <stdbool.h>
#include "esp_err.h"

typedef enum {
    DOOR_ACTION_LOCK = 0,
    DOOR_ACTION_UNLOCK = 1
} door_action_t;

esp_err_t door_control_init(void);
esp_err_t door_control_start(void);
bool door_control_submit(door_action_t action);
esp_err_t mqtt_control_start(void);

