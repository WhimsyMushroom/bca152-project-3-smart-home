# Wiring and pin allocation

The firmware pin map assumes a classic ESP32-WROOM-32 / ESP32 DevKit board. The kitchen, bathroom, bedroom, and living-room boards use this same sensor wiring. Only the living-room board connects the servo.

| Signal | ESP32 pin | Notes |
|---|---:|---|
| DHT22 DATA | GPIO 4 | Add a 4.7–10 kΩ pull-up from DATA to 3.3 V when the bare sensor/module does not already include one. |
| PIR OUT | GPIO 27 | Confirm that the selected PIR module's output-high level is safe for a 3.3 V ESP32 input. |
| LDR analog output | GPIO 34 / ADC1 channel 6 | Use AO. Power the LDR module so its output never exceeds 3.3 V. GPIO 34 is input-only and ADC1 remains usable while Wi-Fi is active. |
| Servo signal | GPIO 18 | Living room only. LEDC generates 50 Hz PWM. Initial pulse is 1000 µs; unlock is 1850 µs. Calibrate the actual servo before use. |
| Sensor supply | 3V3 | Check each module's rated supply and signal levels. |
| Ground | GND | ESP32 and sensor grounds must be common. Servo supply ground must also join ESP32 ground. |

## Per-board connection diagram

```mermaid
flowchart LR
  ESP[ESP32 DevKit]
  DHT[DHT22]
  PIR[PIR module]
  LDR[LDR module]
  SERVO[Servo, living room only]
  ESP -- GPIO4 / DATA --> DHT
  ESP -- GPIO27 / OUT --> PIR
  ESP -- GPIO34 / AO --> LDR
  ESP -- GPIO18 / PWM, living room only --> SERVO
  ESP -- 3V3 and GND --> DHT
  ESP -- verified supply and common GND --> PIR
  ESP -- 3V3 and GND --> LDR
  SUPPLY[External suitable 5 V supply] -- +5 V / GND --> SERVO
```

## Electrical checks before plugging in

1. Read the exact board and module silkscreen; module pin order varies.
2. Confirm no sensor output can exceed 3.3 V. Never connect an unverified 5 V output to an ESP32 GPIO or ADC pin.
3. Bare DHT22 sensors require a data-line pull-up if the board does not provide one.
4. Confirm the selected PIR board works with the chosen supply and outputs a 3.3 V-safe signal.
5. Confirm the LDR analog output is within the ESP32 ADC input range. The firmware reports ADC raw counts, not calibrated lux.
6. Power the servo from an adequate external supply if needed. Do not draw servo current from the ESP32 3.3 V pin. Tie the supply ground to ESP32 ground.
7. This servo is a classroom model actuator only, not a real door lock.

