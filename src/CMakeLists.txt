idf_component_register(
    SRCS "main.c" "sensor.c" "network.c" "influx.c" "door_control.c"
    INCLUDE_DIRS "." "../include"
    REQUIRES driver esp_adc esp_wifi esp_event esp_netif nvs_flash esp_http_client mqtt mbedtls lwip esp_timer
)

