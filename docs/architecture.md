# Firmware architecture and FreeRTOS notes

## Data path

Each physical board is flashed with exactly one PlatformIO environment, which compiles the room and device identifiers into that image. All boards use the same pins and reusable C modules.

```text
DHT22 + PIR + LDR -> sensor_acquire -> bounded sample queue -> influx_upload -> InfluxDB
                                                        living room only:
MQTT broker -> ESP-MQTT event callback -> command queue -> servo_control -> LEDC servo PWM
```

## Tasks

| Task | Priority | Stack | Schedule | Responsibility |
|---|---:|---:|---|---|
| `sensor_acquire` | 6 | 4096 bytes | 1000 ms period | Reads PIR and ADC1 LDR; reads DHT22 only when its minimum interval has elapsed; timestamps and queues valid records. |
| `influx_upload` | 4 | 8192 bytes | 10000 ms period | Drains up to 16 records, rejects unsynchronized timestamps, then sends one authenticated InfluxDB v2 line-protocol batch over HTTP. |
| `servo_control` | 5 | 3072 bytes | Blocks on a 4-command queue | Applies lock/unlock PWM and uses a timed queue wait to auto-lock after 5 seconds without blocking sampling. Living-room profile only. |
| ESP-MQTT event loop | ESP-IDF managed | ESP-IDF configured | Event-driven | Resubscribes after reconnect; callback validates the exact topic and payload then enqueues an action with zero wait. |

The sample queue has 16 entries to retain per-second readings between ten-second network writes. If full, the producer discards the oldest sample and logs that loss. If Wi-Fi is down at an upload boundary, the current batch is discarded and reported; sampling continues and the next interval can upload fresh records.

## DHT22 sampling

The project task polls environmental and digital inputs at 1 Hz to meet the assignment's approximate acquisition period. The DHT22 bus itself is read no faster than every 2.5 seconds. Between DHT22 reads, the most recent valid temperature and humidity are included with `dht_age_s`, while PIR and LDR values are newly sampled. A failed DHT22 read does not generate a measurement record.

## Network recovery and time

ESP-IDF Wi-Fi station mode reconnects after disconnection. SNTP starts after the first IP address is acquired. Influx uploads are skipped until timestamps reach a plausible synchronized UTC epoch. Each request uses the configured Influx write token and ESP-IDF's certificate bundle for HTTPS verification. The default local deployment uses a private HTTP endpoint; use HTTPS for remote hosting.

The living-room MQTT client starts after Wi-Fi receives an IP address. ESP-MQTT reconnects and the `MQTT_EVENT_CONNECTED` handler subscribes again. MQTT message handling is short and does not wait for the servo or perform network operations.

