# ESP32 alarm clock

Alarm clock firmware for an ESP32 DevKit v1 with a 16x2 I2C LCD, rotary encoder with push button,
two buttons and a MAX98357A amplifier. Time comes from the internet over WiFi.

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
| Menu | move | accept | home | accept |
| Set time/alarm | change value | next field / save | previous field (hold: cancel) | save |
| Sync interval | change days | save | cancel | save |
| WiFi list | move | accept | back | accept |
| Text entry | change character | add character | delete (hold: cancel) | done (hold: a/A/0/symbol) |
| Backlight menu | move | accept | back (hold: home) | accept |
| WPS wait | - | - | cancel | - |

Turning fast moves in steps of 5 when setting minutes or choosing characters.
A hold is one second.

## Menu

| Item | What it does |
|---|---|
| Alarm time | set the time; saving also switches the alarm on |
| Alarm on/off | toggle the alarm |
| WiFi setup | scan, pick or type a network, enter the password |
| WiFi WPS | get the network from the router's WPS button |
| Set time | set hours and minutes by hand |
| Sync now | fetch the time immediately |
| Sync interval | 1 to 14 days, default 3 |
| Backlight | night settings, below |
| Time zone | pick a city; the number before it is its standard UTC offset |
| DST:auto | press to step through auto, off and on |

## Time zone

| DST | Time shown |
|---|---|
| auto | follows the city's daylight saving rules |
| off | standard time all year |
| on | summer time all year |

The default is Madrid. The cities are listed in `src/clock/zones.h`. After each time sync the clock
downloads their current rules from [posix_tz_db](https://github.com/nayarsystems/posix_tz_db) over
HTTPS and keeps them in flash. If that fails it keeps the rules it has.
Changing the city or DST changes the displayed time, also a manually set one.

## Backlight at night

| Night mode | Backlight |
|---|---|
| off | always on |
| prog | off from "Light off at" until "Light on at" |
| on | always off, also in daytime and while the time is unknown |

Press the encoder on "Night mode" to step through off, prog and on.

| Item in "Backlight" | Range | Default |
|---|---|---|
| Night mode | off / prog / on | off |
| Light off at | HH:MM | 22:00 |
| Light on at | HH:MM | 07:00 |
| Nightlight time | 5 to 600 s | 35 s |

- While the light is meant to be off, the first press or turn only turns the light on. Each input restarts the Nightlight time.
- When it runs out only the light goes off; the screen stays.
- A ringing alarm turns the light on, and the first press snoozes or stops it.
- While the light is meant to be off, Left on the home screen turns the light off at once.
- In prog mode the light stays on while the time is unknown.

## Behaviour

- The alarm rings for at most 5 minutes. Snooze is 9 minutes. Stopping it keeps it on for the next day.
- The time syncs at start-up and then at the chosen interval; a failed sync retries after 15 minutes.
  The radio is off the rest of the time.
- After 10 minutes without input any screen returns home and unsaved input is discarded.
- The board has no battery clock: after a power cut the time is unknown until a sync or manual setting,
  and the alarm does not ring before that.
- Alarm, night and time zone settings, zone rules, sync interval and WiFi credentials are kept in flash (NVS).

## WiFi

**By hand:** choose "WiFi setup" and pick a network, or "Other..." to type its name. Passwords are
at least 8 characters; leave it empty for an open network. The new network is saved only if the
clock can connect to it.
The clock remembers one network only, so a new one (by hand or WPS) replaces the old one.

> **Important: the last character shown is only a candidate.** It is not part of the text until you
> accept it with the **encoder press**. **Right** means "done" and does **not** accept the candidate.
>
> To enter each character: turn to choose it, then press the encoder. After the last one, check the
> count on the top line (an 11-character password shows `Password 11/63`), then press Right.

**WPS:** choose "WiFi WPS" and press the router's WPS button within two minutes.
Push-button mode only; WPA3-only networks do not support WPS.

## Build and flash

Needs the ESP32 Arduino core 3.3.x (tested with 3.3.13) and the LiquidCrystal_I2C library.

    arduino-cli compile --fqbn esp32:esp32:esp32doit-devkit-v1 .
    arduino-cli upload  --fqbn esp32:esp32:esp32doit-devkit-v1 -p /dev/ttyUSB0 .

If the port is busy, close the Arduino IDE's Serial Monitor.

## Tests

    tests/run.sh

Runs on the PC (needs g++ and Python 3). Covers menus, text entry, alarm logic and the diagram tool.
Interrupts, LCD, WiFi and sound are checked on the board.

## Message diagrams

The firmware prints every message between tasks on the serial port (115200 baud):

    #T,<seq>,<microseconds>,<S sent|R received|F failed>,<from>,<to>,<type>
    #D,<number of trace records dropped so far>

Message contents are never printed. Capture the port to a file, then:

    tools/log2uml.py serial.log --exclude CLOCK_STATE SCREEN > diagram.puml

Set `TRACE_ENABLED` to `false` in `src/config.h` to switch the trace off.

## Structure

`alarmclock.ino` creates the tasks. They communicate only through message queues (`src/bus`).

| Task | Folder | Owns |
|---|---|---|
| Input | `src/input` | encoder and buttons |
| UI | `src/ui` | menu state machine |
| Display | `src/display` | LCD |
| Clock | `src/clock` | time and alarm |
| Net | `src/net` | WiFi, WPS and time sync |
| Sound | `src/sound` | amplifier |

## Known issues

- The tone period is a whole number of samples, so the 2200 Hz setting plays at about 2286 Hz
  (48000 / 21).
- The WiFi password is shown on the LCD while you type it.

## License

MIT, see `LICENSE`.
