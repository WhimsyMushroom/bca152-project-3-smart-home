#include <string.h>

#include "app_config.h"
#include "door_control.h"
#include "esp_check.h"
#include "esp_crt_bundle.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "mqtt_client.h"
#include "driver/ledc.h"

static const char *TAG = "door";

#if HAS_SERVO
static QueueHandle_t s_command_queue;
static esp_mqtt_client_handle_t s_mqtt_client;

static esp_err_t servo_write_pulse(uint32_t pulse_us)
{
    const uint32_t period_us = 20000;
    const uint32_t max_duty = (1U << LEDC_TIMER_16_BIT) - 1U;
    uint32_t duty = (pulse_us * max_duty) / period_us;
    esp_err_t err = ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    if (err == ESP_OK) {
        err = ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
    }
    return err;
}

static void door_task(void *arg)
{
    (void)arg;
    bool unlocked = false;
    int64_t return_at_us = 0;
    ESP_LOGI(TAG, "Door control task running; resting position is locked");

    for (;;) {
        TickType_t wait_ticks = portMAX_DELAY;
        if (unlocked) {
            int64_t remaining_us = return_at_us - esp_timer_get_time();
            if (remaining_us <= 0) {
                (void)servo_write_pulse(1000);
                unlocked = false;
                ESP_LOGI(TAG, "Unlock timer expired; servo returned to locked position");
                continue;
            }
            wait_ticks = pdMS_TO_TICKS((uint32_t)((remaining_us + 999) / 1000));
        }

        door_action_t action;
        if (xQueueReceive(s_command_queue, &action, wait_ticks) == pdTRUE) {
            if (action == DOOR_ACTION_UNLOCK) {
                if (servo_write_pulse(1850) == ESP_OK) {
                    unlocked = true;
                    return_at_us = esp_timer_get_time() +
                                   ((int64_t)SERVO_UNLOCK_DURATION_MS * 1000LL);
                    ESP_LOGI(TAG, "Unlock accepted; will return to locked position in %d ms",
                             SERVO_UNLOCK_DURATION_MS);
                } else {
                    ESP_LOGE(TAG, "Servo PWM update failed while unlocking");
                }
            } else {
                if (servo_write_pulse(1000) == ESP_OK) {
                    unlocked = false;
                    return_at_us = 0;
                    ESP_LOGI(TAG, "Lock command accepted; servo returned to locked position");
                } else {
                    ESP_LOGE(TAG, "Servo PWM update failed while locking");
                }
            }
        } else if (unlocked) {
            (void)servo_write_pulse(1000);
            unlocked = false;
            return_at_us = 0;
            ESP_LOGI(TAG, "Unlock timer expired; servo returned to locked position");
        }
    }
}

static void mqtt_event_handler(void *handler_arg, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    (void)handler_arg;
    (void)base;
    esp_mqtt_event_handle_t event = (esp_mqtt_event_handle_t)event_data;

    if (event_id == MQTT_EVENT_CONNECTED) {
        int message_id = esp_mqtt_client_subscribe(s_mqtt_client, MQTT_COMMAND_TOPIC, 1);
        ESP_LOGI(TAG, "MQTT connected; subscribed to %s (message id=%d)",
                 MQTT_COMMAND_TOPIC, message_id);
    } else if (event_id == MQTT_EVENT_DISCONNECTED) {
        ESP_LOGW(TAG, "MQTT disconnected; the ESP-MQTT client will retry and resubscribe");
    } else if (event_id == MQTT_EVENT_ERROR) {
        ESP_LOGW(TAG, "MQTT transport error reported");
    } else if (event_id == MQTT_EVENT_DATA) {
        if (event->retain) {
            ESP_LOGW(TAG, "Ignored retained MQTT command");
            return;
        }
        size_t expected_topic_len = strlen(MQTT_COMMAND_TOPIC);
        if (event->topic == NULL || event->topic_len != (int)expected_topic_len ||
            memcmp(event->topic, MQTT_COMMAND_TOPIC, expected_topic_len) != 0) {
            ESP_LOGW(TAG, "Ignored command on an unexpected MQTT topic");
            return;
        }

        if (event->data == NULL || event->data_len <= 0 || event->data_len > 8) {
            ESP_LOGW(TAG, "Ignored malformed or oversized MQTT payload");
            return;
        }
        if (event->data_len == 6 && memcmp(event->data, "unlock", 6) == 0) {
            if (!door_control_submit(DOOR_ACTION_UNLOCK)) {
                ESP_LOGW(TAG, "Unlock ignored because the actuator queue is full");
            }
        } else if (event->data_len == 4 && memcmp(event->data, "lock", 4) == 0) {
            if (!door_control_submit(DOOR_ACTION_LOCK)) {
                ESP_LOGW(TAG, "Lock ignored because the actuator queue is full");
            }
        } else {
            ESP_LOGW(TAG, "Ignored unsupported MQTT payload");
        }
    }
}
#endif

esp_err_t door_control_init(void)
{
#if HAS_SERVO
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_16_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 50,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "LEDC timer configuration failed");
    ledc_channel_config_t channel = {
        .gpio_num = SERVO_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
        .hpoint = 0,
    };
    ESP_RETURN_ON_ERROR(ledc_channel_config(&channel), TAG, "LEDC channel configuration failed");
    ESP_RETURN_ON_ERROR(servo_write_pulse(1000), TAG, "Could not set initial locked position");

    s_command_queue = xQueueCreate(4, sizeof(door_action_t));
    if (s_command_queue == NULL) {
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "Servo PWM initialized on GPIO%d at 50 Hz", SERVO_GPIO);
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

esp_err_t door_control_start(void)
{
#if HAS_SERVO
    if (xTaskCreate(door_task, "servo_control", 3072, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

bool door_control_submit(door_action_t action)
{
#if HAS_SERVO
    return s_command_queue != NULL && xQueueSend(s_command_queue, &action, 0) == pdTRUE;
#else
    (void)action;
    return false;
#endif
}

esp_err_t mqtt_control_start(void)
{
#if HAS_SERVO
    if (MQTT_BROKER_URI[0] == '\0') {
        ESP_LOGW(TAG, "MQTT broker URI is not configured");
        return ESP_ERR_INVALID_STATE;
    }
    esp_mqtt_client_config_t config = {
        .broker.address.uri = MQTT_BROKER_URI,
        .broker.verification.crt_bundle_attach = esp_crt_bundle_attach,
        .credentials.client_id = DEVICE_ID,
        .credentials.username = MQTT_USERNAME,
        .credentials.authentication.password = MQTT_PASSWORD,
        .session.keepalive = 60,
    };
    s_mqtt_client = esp_mqtt_client_init(&config);
    if (s_mqtt_client == NULL) {
        return ESP_ERR_NO_MEM;
    }
    ESP_RETURN_ON_ERROR(esp_mqtt_client_register_event(s_mqtt_client, ESP_EVENT_ANY_ID,
                                                       mqtt_event_handler, NULL),
                        TAG, "MQTT event handler registration failed");
    return esp_mqtt_client_start(s_mqtt_client);
#else
    return ESP_ERR_NOT_SUPPORTED;
#endif
}

