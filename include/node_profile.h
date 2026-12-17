#pragma once

/* The build profile assigns one physical ESP32 to one room. */
#if defined(PROFILE_KITCHEN)
#define ROOM_ID "kitchen"
#define DEVICE_ID "esp32-kitchen"
#define HAS_SERVO 0
#elif defined(PROFILE_BATHROOM)
#define ROOM_ID "bathroom"
#define DEVICE_ID "esp32-bathroom"
#define HAS_SERVO 0
#elif defined(PROFILE_BEDROOM)
#define ROOM_ID "bedroom"
#define DEVICE_ID "esp32-bedroom"
#define HAS_SERVO 0
#elif defined(PROFILE_LIVING_ROOM)
#define ROOM_ID "living_room"
#define DEVICE_ID "esp32-living-room"
#define HAS_SERVO 1
#else
#error "Select exactly one room build profile in platformio.ini"
#endif

/* Pin map for a classic ESP32 DevKit / ESP32-WROOM-32 board. */
#define DHT22_GPIO 4
#define PIR_GPIO 27
#define LDR_ADC_GPIO 34       /* ADC1_CHANNEL_6; ADC1 works while Wi-Fi is active. */
#define SERVO_GPIO 18         /* Living-room profile only; LEDC PWM output. */

