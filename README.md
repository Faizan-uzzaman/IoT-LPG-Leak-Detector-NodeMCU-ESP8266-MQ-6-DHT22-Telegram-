# IoT LPG Leak Detector

A 5th-semester mini project at Jnan Chandra Ghosh Polytechnic, built by a
two-person team. A NodeMCU ESP8266 reads an MQ-6 gas sensor and DHT22, sounds a
buzzer, and sends warning and danger messages to a Telegram chat. It is an
alert-only prototype; it does not operate a gas valve.

## Hardware and wiring

| Part | Connection |
| --- | --- |
| MQ-6 module VCC / GND | 5 V / GND |
| MQ-6 analog output | Through two 10 kΩ resistors as a voltage divider to A0 |
| Divider | MQ-6 AO → 10 kΩ → A0 → 10 kΩ → GND |
| DHT22 VCC / GND / DATA | 3.3 V / GND / D5 |
| DHT22 pull-up | 10 kΩ from DATA to 3.3 V (many DHT22 modules include one) |
| Active buzzer | 5 V supply to buzzer +; buzzer − to NPN transistor collector; emitter to GND |
| Buzzer transistor | D6 → 1 kΩ → base; add a base-to-GND pull-down if available |
| Push button | Between D7 and GND; firmware uses `INPUT_PULLUP` |
| Common ground | Connect NodeMCU, MQ-6, buzzer supply, and transistor grounds |

```text
MQ-6 AO (up to 5 V) ── 10 kΩ ──┬── NodeMCU A0
                                └── 10 kΩ ── GND

3.3 V ── DHT22 VCC             NodeMCU D5 ── DHT22 DATA
GND   ── DHT22 GND             DATA ── 10 kΩ ── 3.3 V

5 V ── buzzer (+)              NodeMCU D6 ── 1 kΩ ── NPN base
       buzzer (−) ── NPN collector       NPN emitter ── GND
NodeMCU D7 ── push button ── GND
```

The divider halves the MQ-6 analog voltage (5 V becomes about 2.5 V). Confirm
the voltage range of your particular NodeMCU A0 input and sensor module before
connecting them; never apply more than the board's specified A0 maximum. The
transistor switches the buzzer current so it is not drawn from a GPIO pin.

## Firmware setup

1. Install the ESP8266 board package in Arduino IDE and select a NodeMCU
   (ESP-12E) board.
2. Install the **DHT sensor library** by Adafruit (and its Adafruit Unified
   Sensor dependency) from Library Manager.
3. Open `lpg_leak_detector.ino` and set `WIFI_SSID`, `WIFI_PASS`, `TG_TOKEN`,
   and `TG_CHAT_ID`. Keep real credentials private; do not commit them.
4. Create a Telegram bot with BotFather, start a chat with it, and obtain the
   chat ID. Upload the sketch.

On startup, the sensor has a 3-minute warm-up followed by 60 seconds of
clean-air baseline calibration. Keep the device in known clean air throughout
both phases. Thereafter it averages ten ADC reads for each one-second sample
and raises an alert only after a threshold remains exceeded for ten consecutive
samples. Warning and danger thresholds are offsets from the learned baseline;
the temperature/humidity compensation and thresholds need validation for the
specific sensor and environment. Press the button to silence the buzzer for the
current alarm; a cleared alarm resets the silence state.

Telegram delivery requires Wi-Fi and configured bot credentials. The firmware
currently disables TLS certificate verification for this prototype; do not
rely on this for a production device or send sensitive information through it.

## Safety

This student prototype is not a certified gas detector or life-safety device.
MQ-6 readings depend on sensor warm-up, calibration, placement, aging, and
environment. It may fail to detect a leak, so keep certified detectors in
service and follow local emergency guidance. On suspected LPG leakage, avoid
flames and electrical switches, leave the area, and contact emergency services
from a safe location. The project makes no automatic shutoff.
