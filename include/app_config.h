#pragma once

#include "node_profile.h"

/* Copy config/secrets.h.example to include/secrets.h and edit the values. */
#if defined(__has_include)
#if __has_include("secrets.h")
#include "secrets.h"
#endif
#endif

#ifndef WIFI_SSID
#define WIFI_SSID ""
#endif
#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD ""
#endif
#ifndef INFLUX_BASE_URL
#define INFLUX_BASE_URL ""
#endif
#ifndef INFLUX_ORG
#define INFLUX_ORG "BCA152"
#endif
#ifndef INFLUX_BUCKET
#define INFLUX_BUCKET "smart-home"
#endif
#ifndef INFLUX_WRITE_TOKEN
#define INFLUX_WRITE_TOKEN ""
#endif
#ifndef MQTT_BROKER_URI
#define MQTT_BROKER_URI ""
#endif
#ifndef MQTT_USERNAME
#define MQTT_USERNAME ""
#endif
#ifndef MQTT_PASSWORD
#define MQTT_PASSWORD ""
#endif
#ifndef MQTT_TOPIC_PREFIX
#define MQTT_TOPIC_PREFIX "bca152/project3/change-this"
#endif

#define SENSOR_SAMPLE_PERIOD_MS 1000
#define INFLUX_UPLOAD_PERIOD_MS 10000
#define SERVO_UNLOCK_DURATION_MS 5000

#define MQTT_COMMAND_TOPIC MQTT_TOPIC_PREFIX "/" ROOM_ID "/door/cmd"

