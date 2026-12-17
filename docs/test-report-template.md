# Project 3 integrated test report

Fill this report using actual hardware and service evidence. Do not mark an acceptance criterion complete based on a source file or screenshot of a static dataset alone.

## Run details

- Date:
- Operator(s):
- ESP32 board/module model:
- DHT22/PIR/LDR/servo module models:
- Computer LAN IPv4 address:
- InfluxDB/Grafana/Mosquitto versions:
- Integrated run start time (include timezone):
- Integrated run end time (include timezone):
- Total simultaneous operating time (minimum 5 minutes):

## Acceptance results

| Test | Procedure and observation | Pass/Fail | Evidence file or link |
|---|---|---|---|
| Node identification | Confirm four distinct physical boards and room IDs in serial output. | | |
| Sensor operation | Induce temperature/humidity, motion, and light changes for each room. | | |
| Data logging | Confirm timestamped `home_sensor` records with each room/device tag. | | |
| Dashboard | Confirm all four rooms, current/history, units, and the selected time range. | | |
| Alert | Trigger and clear the humidity threshold alert; record notification/state behavior. | | |
| Valid remote actuation | Publish `unlock`; record servo movement and automatic return after five seconds. | | |
| Invalid command | Publish an unsupported payload and confirm no servo action plus a diagnostic log. | | |
| RTOS concurrency | Confirm new sensor data arrives while servo is unlocked. | | |
| MQTT recovery | Interrupt and restore broker/network; confirm resubscription and a successful new command. | | |
| Wi-Fi recovery | Interrupt and restore Wi-Fi; confirm reconnection and new timestamped records. | | |
| Reproducible build/flash | Build and flash each environment with the recorded PlatformIO setup. | | |

## Data quality and limitations

- Invalid/rejected readings and count:
- Dropped queue records and count:
- DHT22 age observed in Grafana:
- Network interruptions and recovery duration:
- Sensor accuracy/placement limitations:
- Wi-Fi/cloud availability limitations:
- Other observations:

## Evidence checklist

- [ ] Serial logs for all four device IDs
- [ ] InfluxDB records filtered by each room
- [ ] Grafana dashboard during the integrated live run
- [ ] Alert state/evidence
- [ ] Photographs of the four wired nodes
- [ ] MQTT unlock, automatic return, and invalid-payload demonstration
- [ ] Short demonstration video or link

