# ESP32 alarm clock

Alarm clock for an ESP32 DevKit v1 with a 16x2 I2C LCD, rotary encoder with push button,
two buttons and a MAX98357A amplifier.

## Wiring (defined in `src/config.h`)

| Part | GPIO |
|---|---|
| LCD SDA / SCL (address 0x27) | 21 / 22 |
| Encoder CLK / DT / switch | 32 / 33 / 35 |
| Left / right button (to GND) | 12 / 15 |
| Amplifier BCLK / LRC / DIN | 5 / 25 / 26 |

GPIO12 must not be pulled high at reset. GPIO35 needs the pull-up on the encoder board.

## Controls

| Screen | Turn (clockwise = up) | Encoder press | Left | Right |
|---|---|---|---|---|
| Home | - | hold: alarm on/off | - | menu |
| Ringing | - | snooze | stop | stop |
| Snoozed | - | restart snooze | cancel | menu |
| Menu | move | accept | back | accept |
| Set time/alarm | change value | next field / save | previous field (hold: cancel) | save |
| WiFi list | move | accept | back | accept |
| Text entry | change character | add character | delete (hold: cancel) | done (hold: a/A/0/symbol) |

In text entry only characters added with the encoder press are saved.

## Build and flash

    arduino-cli compile --fqbn esp32:esp32:esp32doit-devkit-v1 .
    arduino-cli upload  --fqbn esp32:esp32:esp32doit-devkit-v1 -p /dev/ttyUSB0 .

Needs the ESP32 core 3.3.x and the LiquidCrystal_I2C library.

## Tests

    tests/run.sh

## Message diagrams

Capture the serial port (115200 baud) to a file, then:

    tools/log2uml.py serial.log --exclude CLOCK_STATE SCREEN > diagram.puml

## Tasks

| Task | Owns |
|---|---|
| Input | encoder and buttons |
| UI | menu state machine |
| Display | LCD |
| Clock | time and alarm |
| Net | WiFi and NTP |
| Sound | amplifier |

WiFi name and password are entered on the device and kept in flash (NVS).

Instead of typing them, choose "WiFi WPS" and press the WPS button on the router
within two minutes. Left cancels. Only push-button WPS is supported.
