#include <stdbool.h>
#include <stdlib.h>
#include <time.h>

#include "app_config.h"
#include "door_control.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "influx.h"
#include "network.h"
#include "sensor.h"
#include "nvs_flash.h"

static const char *TAG = "smart_home";
#define SAMPLE_QUEUE_DEPTH 16
static QueueHandle_t s_samples;

static void sensor_task(void *context)
{
    QueueHandle_t queue = (QueueHandle_t)context;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(SENSOR_SAMPLE_PERIOD_MS);

    ESP_LOGI(TAG, "Sensor task started for room=%s device=%s", ROOM_ID, DEVICE_ID);
    for (;;) {
        sensor_sample_t sample = {0};
        esp_err_t err = sensor_read(&sample);
        if (err == ESP_OK) {
            sample.rssi_dbm = network_is_connected() ? (int16_t)network_get_rssi_dbm() : 0;
            if (xQueueSend(queue, &sample, 0) != pdTRUE) {
                sensor_sample_t oldest;
                (void)xQueueReceive(queue, &oldest, 0);
                if (xQueueSend(queue, &sample, 0) == pdTRUE) {
                    ESP_LOGW(TAG, "Sample queue was full; discarded its oldest record");
                }
            }
        } else {
            ESP_LOGW(TAG, "Sensor sample rejected (%s); no invalid environmental record queued",
                     esp_err_to_name(err));
        }
        vTaskDelayUntil(&last_wake, period);
    }
}

static void upload_task(void *context)
{
    QueueHandle_t queue = (QueueHandle_t)context;
    const TickType_t upload_period = pdMS_TO_TICKS(INFLUX_UPLOAD_PERIOD_MS);
    TickType_t last_wake = xTaskGetTickCount();

    ESP_LOGI(TAG, "Influx upload task started; target interval=%d ms", INFLUX_UPLOAD_PERIOD_MS);
    for (;;) {
        vTaskDelayUntil(&last_wake, upload_period);
        sensor_sample_t batch[SAMPLE_QUEUE_DEPTH];
        size_t count = 0;
        while (count < SAMPLE_QUEUE_DEPTH &&
               xQueueReceive(queue, &batch[count], 0) == pdTRUE) {
            if ((batch[count].timestamp_us / 1000000LL) >= 1735689600LL) {
                ++count;
            } else {
                ESP_LOGW(TAG, "Dropped a sample with an unsynchronized timestamp");
            }
        }
        if (count == 0) {
            ESP_LOGW(TAG, "No valid timestamped samples available for this upload interval");
            continue;
        }
        if (!network_is_connected()) {
            ESP_LOGW(TAG, "Upload skipped: Wi-Fi is disconnected; queued samples were discarded");
            continue;
        }

        esp_err_t err = influx_write_batch(batch, count);
        if (err == ESP_OK) {
            const sensor_sample_t *latest = &batch[count - 1];
            ESP_LOGI(TAG, "Uploaded %u records for %s; latest temp=%d.%d C humidity=%u.%u%% motion=%d light_raw=%u",
                     (unsigned int)count, ROOM_ID,
                     latest->temperature_tenths_c / 10,
                     abs(latest->temperature_tenths_c % 10),
                     latest->humidity_tenths_pct / 10,
                     latest->humidity_tenths_pct % 10,
                     latest->motion ? 1 : 0,
                     latest->light_raw);
        } else {
            ESP_LOGW(TAG, "Influx write failed: %s", esp_err_to_name(err));
        }
    }
}

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    } else {
        ESP_ERROR_CHECK(err);
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(sensor_init());

    s_samples = xQueueCreate(SAMPLE_QUEUE_DEPTH, sizeof(sensor_sample_t));
    if (s_samples == NULL) {
        ESP_LOGE(TAG, "Could not create sensor queue");
        abort();
    }

#if HAS_SERVO
    ESP_ERROR_CHECK(door_control_init());
    ESP_ERROR_CHECK(door_control_start());
#endif

    BaseType_t created = xTaskCreate(sensor_task, "sensor_acquire", 4096, s_samples, 6, NULL);
    if (created != pdPASS) {
        ESP_LOGE(TAG, "Could not create sensor task");
        abort();
    }
    created = xTaskCreate(upload_task, "influx_upload", 8192, s_samples, 4, NULL);
    if (created != pdPASS) {
        ESP_LOGE(TAG, "Could not create upload task");
        abort();
    }

    err = network_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi setup failed (%s); sensor sampling remains active", esp_err_to_name(err));
    }
    ESP_LOGI(TAG, "Node ready: room=%s device=%s servo=%s", ROOM_ID, DEVICE_ID,
             HAS_SERVO ? "enabled" : "disabled");
}

