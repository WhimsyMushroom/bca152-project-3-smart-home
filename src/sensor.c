#include <stdbool.h>
#include <stdint.h>
#include <sys/time.h>

#include "app_config.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "sensor.h"

static const char *TAG = "sensors";
static adc_oneshot_unit_handle_t s_adc1;
static int16_t s_last_temperature_tenths_c;
static uint16_t s_last_humidity_tenths_pct;
static int64_t s_last_dht_read_us;
static bool s_have_dht_value;

#define DHT22_MIN_READ_INTERVAL_US 2500000LL

static bool wait_for_level(int pin, int expected, int timeout_us)
{
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(pin) != expected) {
        if ((esp_timer_get_time() - start) > timeout_us) {
            return false;
        }
    }
    return true;
}

static esp_err_t read_dht22(int16_t *temperature_tenths, uint16_t *humidity_tenths)
{
    uint8_t data[5] = {0};

    gpio_set_direction(DHT22_GPIO, GPIO_MODE_OUTPUT_OD);
    gpio_set_level(DHT22_GPIO, 0);
    esp_rom_delay_us(1100);
    gpio_set_level(DHT22_GPIO, 1);
    gpio_set_direction(DHT22_GPIO, GPIO_MODE_INPUT);
    gpio_set_pull_mode(DHT22_GPIO, GPIO_PULLUP_ONLY);

    if (!wait_for_level(DHT22_GPIO, 0, 120) ||
        !wait_for_level(DHT22_GPIO, 1, 120) ||
        !wait_for_level(DHT22_GPIO, 0, 120)) {
        return ESP_ERR_TIMEOUT;
    }

    for (int bit = 0; bit < 40; ++bit) {
        if (!wait_for_level(DHT22_GPIO, 1, 100)) {
            return ESP_ERR_TIMEOUT;
        }
        int64_t high_start = esp_timer_get_time();
        if (!wait_for_level(DHT22_GPIO, 0, 120)) {
            return ESP_ERR_TIMEOUT;
        }
        int64_t high_width = esp_timer_get_time() - high_start;
        data[bit / 8] <<= 1;
        if (high_width > 45) {
            data[bit / 8] |= 1;
        }
    }

    uint8_t checksum = (uint8_t)(data[0] + data[1] + data[2] + data[3]);
    if (checksum != data[4]) {
        return ESP_ERR_INVALID_CRC;
    }

    uint16_t humidity = (uint16_t)(((uint16_t)data[0] << 8) | data[1]);
    uint16_t raw_temperature = (uint16_t)(((uint16_t)data[2] << 8) | data[3]);
    int16_t temperature = (int16_t)(raw_temperature & 0x7FFF);
    if ((raw_temperature & 0x8000) != 0) {
        temperature = (int16_t)-temperature;
    }
    if (humidity > 1000 || temperature < -400 || temperature > 800) {
        return ESP_ERR_INVALID_RESPONSE;
    }

    *temperature_tenths = temperature;
    *humidity_tenths = humidity;
    return ESP_OK;
}

esp_err_t sensor_init(void)
{
    gpio_config_t input_config = {
        .pin_bit_mask = (1ULL << PIR_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&input_config), TAG, "PIR GPIO setup failed");

    ESP_RETURN_ON_ERROR(gpio_reset_pin(DHT22_GPIO), TAG, "DHT22 GPIO reset failed");
    ESP_RETURN_ON_ERROR(gpio_set_direction(DHT22_GPIO, GPIO_MODE_INPUT), TAG, "DHT22 GPIO setup failed");
    ESP_RETURN_ON_ERROR(gpio_set_pull_mode(DHT22_GPIO, GPIO_PULLUP_ONLY), TAG, "DHT22 pull-up setup failed");

    const adc_oneshot_unit_init_cfg_t adc_init = {.unit_id = ADC_UNIT_1};
    ESP_RETURN_ON_ERROR(adc_oneshot_new_unit(&adc_init, &s_adc1), TAG, "ADC1 setup failed");
    const adc_oneshot_chan_cfg_t channel_config = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    ESP_RETURN_ON_ERROR(adc_oneshot_config_channel(s_adc1, ADC_CHANNEL_6, &channel_config),
                        TAG, "LDR ADC channel setup failed");

    ESP_LOGI(TAG, "DHT22 GPIO%d, PIR GPIO%d, LDR ADC1 GPIO%d initialized",
             DHT22_GPIO, PIR_GPIO, LDR_ADC_GPIO);
    return ESP_OK;
}

esp_err_t sensor_read(sensor_sample_t *sample)
{
    if (sample == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    int raw_light = 0;
    ESP_RETURN_ON_ERROR(adc_oneshot_read(s_adc1, ADC_CHANNEL_6, &raw_light), TAG, "LDR ADC read failed");

    int64_t now_us = esp_timer_get_time();
    if (!s_have_dht_value || (now_us - s_last_dht_read_us) >= DHT22_MIN_READ_INTERVAL_US) {
        ESP_RETURN_ON_ERROR(read_dht22(&s_last_temperature_tenths_c,
                                       &s_last_humidity_tenths_pct), TAG, "DHT22 read failed");
        s_last_dht_read_us = esp_timer_get_time();
        s_have_dht_value = true;
    }

    sample->temperature_tenths_c = s_last_temperature_tenths_c;
    sample->humidity_tenths_pct = s_last_humidity_tenths_pct;
    sample->dht_age_s = (uint8_t)((esp_timer_get_time() - s_last_dht_read_us) / 1000000LL);
    sample->light_raw = (uint16_t)raw_light;
    sample->motion = gpio_get_level(PIR_GPIO) != 0;
    struct timeval now;
    gettimeofday(&now, NULL);
    sample->timestamp_us = ((int64_t)now.tv_sec * 1000000LL) + now.tv_usec;
    return ESP_OK;
}

