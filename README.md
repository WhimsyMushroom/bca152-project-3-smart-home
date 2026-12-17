# BCA152 Project 3: Four-Room ESP32 Smart Home

This folder is a PlatformIO project for the assignment in `BCA152 - Project 3.docx`. It provides one native ESP-IDF firmware codebase with four separate room builds, FreeRTOS sensor and upload tasks, InfluxDB line-protocol writes, a provisioned Grafana dashboard, and living-room MQTT servo control.

The firmware uses `app_main()` and ESP-IDF C APIs. It does not use Arduino or Arduino-dependent libraries. The hardware assumptions are classic ESP32 DevKit / ESP32-WROOM-32 boards and the pin map in `docs/wiring.md`.

## What is ready

- Four PlatformIO environments: `kitchen`, `bathroom`, `bedroom`, and `living_room`. Each produces a distinct room/device ID.
- Reusable DHT22, PIR, ADC1 LDR, Wi-Fi, InfluxDB, and MQTT/servo modules.
- Local Docker Compose files for InfluxDB 2, Grafana, and an authenticated Mosquitto broker.
- A Grafana dashboard provisioned with temperature, humidity, motion, LDR, and Wi-Fi signal panels.
- Wiring, task allocation, build/flash, cloud setup, demo, and test report templates.

You will still need to enter your own Wi-Fi details, LAN address, generated database and MQTT credentials, install the PlatformIO/ESP-IDF toolchain and Docker Desktop, connect and check the actual modules, then build and flash each board. Those values depend on your network and must stay out of the shared source files.

## Open in VS Code

Open this folder as the VS Code project: `outputs/BCA152_Project3`.

Install the PlatformIO IDE extension. The project pins PlatformIO Espressif32 6.13.0, which provides ESP-IDF 5.5.3 in its release package. See [PlatformIO ESP-IDF project structure](https://docs.platformio.org/en/latest/frameworks/espidf.html) and the [Espressif32 6.13.0 release notes](https://github.com/platformio/platform-espressif32/releases/tag/v6.13.0).

## Prepare local configuration

From this project folder in PowerShell:

```powershell
Copy-Item config/secrets.h.example include/secrets.h
Copy-Item cloud/.env.example cloud/.env
```

Edit `include/secrets.h` and `cloud/.env` on your computer. Set your 2.4 GHz Wi-Fi SSID/password, the computer's LAN IPv4 address in `INFLUX_BASE_URL` and `MQTT_BROKER_URI`, unique database and MQTT credentials, and a class/team-specific `MQTT_TOPIC_PREFIX`. Do not use `localhost` in firmware settings; it refers to the ESP32 itself.

The example values are placeholders. `include/secrets.h` and `cloud/.env` are ignored by Git. Do not upload real tokens, Wi-Fi passwords, or broker passwords.

## Start local services

Install Docker Desktop and make sure it is running. Initialize the broker password file and start InfluxDB and Mosquitto:

```powershell
.\cloud\init-mqtt.ps1
docker compose --env-file cloud/.env -f cloud/compose.yaml up -d influxdb broker
```

Open InfluxDB at `http://localhost:8086`, sign in with the initial admin account in `cloud/.env`, and create two bucket-scoped tokens for `smart-home`: a write-only token for devices and a read-only token for Grafana. Put the device token in `INFLUX_WRITE_TOKEN` in `include/secrets.h`, and the Grafana token in `INFLUX_GRAFANA_TOKEN` in `cloud/.env`. Then start Grafana:

```powershell
docker compose --env-file cloud/.env -f cloud/compose.yaml up -d grafana
```

Grafana opens at `http://localhost:3000`; sign in with the Grafana credentials from `cloud/.env`. The provisioned BCA152 dashboard is under the `BCA152` folder. If you change the bucket name, also update the bucket literal in `cloud/grafana/dashboards/smart-home.json` and in `include/secrets.h`.

The ESP32 must be on the same reachable LAN as the computer. Allow inbound LAN connections to ports 8086 and 1883 in the computer firewall if required. This starter runs the local prototype over HTTP and MQTT on that private LAN; keep those ports off public networks and do not forward them from your router. For remote use, configure HTTPS and MQTT over TLS; the firmware attaches ESP-IDF's certificate bundle for certificate verification.

## Build and flash

Connect one ESP32 at a time by USB. In the PlatformIO sidebar, choose each environment and select **Build**, then **Upload**. Equivalent CLI commands:

```powershell
pio run -e kitchen
pio run -e kitchen -t upload
pio run -e bathroom -t upload
pio run -e bedroom -t upload
pio run -e living_room -t upload
pio device monitor -b 115200
```

Flash each profile to its own board. Serial output identifies the room and device. The pin map and electrical checks are in `docs/wiring.md`.

## Data schema and sampling

- Measurement: `home_sensor`
- Tags: `room` (`kitchen`, `bathroom`, `bedroom`, `living_room`) and `device_id`
- Fields: `temperature_c` (°C), `humidity_pct` (%), `motion` (integer 0/1), `light_raw` (ADC raw count, 0–4095), `dht_age_s` (age of the last valid DHT22 read), and `rssi_dbm` (Wi-Fi dBm when connected)
- Timestamp: UTC nanoseconds from SNTP synchronized system time
- PIR and ADC are sampled once per second. The DHT22 bus is queried no faster than every 2.5 seconds because the sensor's collection period is over two seconds; the last valid reading is reused between reads and its age stored. Each room batches roughly ten one-second records into an InfluxDB write every ten seconds.

The DHT22 read interval follows the sensor's [datasheet](https://images-na.ssl-images-amazon.com/images/I/D1Z25gUvJSS.pdf). Invalid or checksum-failed DHT22 reads are rejected; no measurement record is queued until a valid environmental reading is available.

## MQTT control

The living-room device subscribes to `<MQTT_TOPIC_PREFIX>/living_room/door/cmd`. Publish the exact payload `unlock` to move the servo to the demonstration unlocked position. It returns to locked after five seconds. Payload `lock` returns it immediately. Other topics, oversized messages, and unsupported payloads are ignored and logged. The MQTT callback queues commands; a separate FreeRTOS task operates the servo.

The demo servo is a model actuator only. Do not attach it to a real entrance or security mechanism.

## Dashboard, alert, and evidence

The provisioned dashboard has a time selector and room legends for temperature (°C), humidity (%), motion state (0/1), LDR ADC raw count, and Wi-Fi signal. The LDR panel does not report lux; calibrate the actual LDR module before using light thresholds.

After live data is flowing, edit **Humidity by room** in Grafana and create an alert for humidity above 70% for five minutes, named `Room humidity high`. Add a contact point if notifications outside Grafana are needed.

Use `docs/test-report-template.md` for the actual five-minute integrated four-node run, induced sensor changes, invalid MQTT command, servo return, and Wi-Fi/MQTT reconnect evidence. Save real logs, Influx/Grafana screenshots, photos, and demo video under `evidence/`. This starter contains no fabricated hardware test results.

## GitHub submission

After replacing placeholders and adding your actual results, create an empty GitHub repository, then run these commands from this project folder:

```powershell
git init
git add .
git commit -m "Initialize BCA152 smart home project"
git branch -M main
git remote add origin <your-github-repository-url>
git push -u origin main
```

Keep `include/secrets.h`, `cloud/.env`, and any local credential files untracked. Commit only real test evidence you are permitted to share.

## Folder guide

- `platformio.ini`, `src/`, `include/`: four-profile native ESP-IDF firmware
- `config/secrets.h.example`: credential template
- `cloud/`: Docker Compose, Grafana provisioning/dashboard, and Mosquitto configuration
- `docs/`: wiring, firmware architecture, and test report template
- `.gitignore`: excludes local secrets and build output

