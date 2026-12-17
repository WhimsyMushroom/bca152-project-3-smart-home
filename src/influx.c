#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_config.h"
#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "influx.h"

static const char *TAG = "influx";

static void append_tenths(char *dst, size_t size, int value)
{
    int magnitude = value < 0 ? -value : value;
    snprintf(dst, size, "%s%d.%d", value < 0 ? "-" : "", magnitude / 10, magnitude % 10);
}

esp_err_t influx_write_batch(const sensor_sample_t *samples, size_t count)
{
    if (samples == NULL || count == 0 || count > 16) {
        return ESP_ERR_INVALID_ARG;
    }
    if (INFLUX_BASE_URL[0] == '\0' || INFLUX_WRITE_TOKEN[0] == '\0') {
        ESP_LOGW(TAG, "InfluxDB URL/token missing; set them in include/secrets.h");
        return ESP_ERR_INVALID_STATE;
    }

    char base_url[192];
    strlcpy(base_url, INFLUX_BASE_URL, sizeof(base_url));
    size_t base_len = strlen(base_url);
    while (base_len > 0 && base_url[base_len - 1] == '/') {
        base_url[--base_len] = '\0';
    }

    char url[384];
    int url_len = snprintf(url, sizeof(url),
                           "%s/api/v2/write?org=%s&bucket=%s&precision=ns",
                           base_url, INFLUX_ORG, INFLUX_BUCKET);
    if (url_len <= 0 || (size_t)url_len >= sizeof(url)) {
        return ESP_ERR_INVALID_SIZE;
    }

    size_t capacity = count * 256 + 1;
    char *body = calloc(capacity, 1);
    if (body == NULL) {
        return ESP_ERR_NO_MEM;
    }
    size_t body_len = 0;
    for (size_t i = 0; i < count; ++i) {
        char temperature[20];
        char humidity[20];
        append_tenths(temperature, sizeof(temperature), samples[i].temperature_tenths_c);
        append_tenths(humidity, sizeof(humidity), samples[i].humidity_tenths_pct);
        int line_len = snprintf(body + body_len, capacity - body_len,
                                "home_sensor,room=%s,device_id=%s temperature_c=%s,humidity_pct=%s,motion=%di,light_raw=%ui,dht_age_s=%ui",
                                ROOM_ID, DEVICE_ID, temperature, humidity,
                                samples[i].motion ? 1 : 0,
                                (unsigned int)samples[i].light_raw,
                                (unsigned int)samples[i].dht_age_s);
        if (line_len <= 0 || (size_t)line_len >= capacity - body_len) {
            free(body);
            return ESP_ERR_INVALID_SIZE;
        }
        body_len += (size_t)line_len;
        if (samples[i].rssi_dbm != 0) {
            line_len = snprintf(body + body_len, capacity - body_len,
                                ",rssi_dbm=%di", samples[i].rssi_dbm);
            if (line_len <= 0 || (size_t)line_len >= capacity - body_len) {
                free(body);
                return ESP_ERR_INVALID_SIZE;
            }
            body_len += (size_t)line_len;
        }
        line_len = snprintf(body + body_len, capacity - body_len, " %lld\n",
                            (long long)(samples[i].timestamp_us * 1000LL));
        if (line_len <= 0 || (size_t)line_len >= capacity - body_len) {
            free(body);
            return ESP_ERR_INVALID_SIZE;
        }
        body_len += (size_t)line_len;
    }

    char authorization[256];
    int auth_len = snprintf(authorization, sizeof(authorization), "Token %s", INFLUX_WRITE_TOKEN);
    if (auth_len <= 0 || (size_t)auth_len >= sizeof(authorization)) {
        free(body);
        return ESP_ERR_INVALID_SIZE;
    }

    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 8000,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        free(body);
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = esp_http_client_set_header(client, "Authorization", authorization);
    if (err == ESP_OK) {
        err = esp_http_client_set_header(client, "Content-Type", "text/plain; charset=utf-8");
    }
    if (err == ESP_OK) {
        err = esp_http_client_set_post_field(client, body, (int)body_len);
    }
    if (err == ESP_OK) {
        err = esp_http_client_perform(client);
    }
    if (err == ESP_OK) {
        int status = esp_http_client_get_status_code(client);
        if (status != 204) {
            ESP_LOGW(TAG, "InfluxDB returned HTTP %d", status);
            err = ESP_FAIL;
        }
    }
    esp_http_client_cleanup(client);
    free(body);
    return err;
}

