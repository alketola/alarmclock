# CLAUDE.md

ESP32 alarm clock firmware (Arduino framework, FreeRTOS). Wiring and controls: README.md.

## Commands
- Build: `arduino-cli --config-file ~/.arduinoIDE/arduino-cli.yaml compile --fqbn esp32:esp32:esp32doit-devkit-v1 .`
- Flash: same with `upload -p /dev/ttyUSB0` instead of `compile`
- Host tests: `tests/run.sh`

## Architecture rules
- Tasks communicate only through `bus_send` / `bus_receive` (`src/bus`). No shared globals,
  no direct FreeRTOS queue calls elsewhere.
- Each piece of hardware has one owning task.
- New message types go in `MESSAGE_TYPES` in `src/bus/messages.h`; the trace names follow from it.
- `src/ui/ui.cpp`, `src/clock/alarm_logic.cpp`, `src/config.h` and `src/bus/messages.h` stay free of
  Arduino headers so the host tests can compile them. Put menu and alarm behaviour there, with a test.
- Pins and timing constants go in `src/config.h`.

## Secrets
WiFi credentials live only in NVS. Never put them in source, print them or add them to the trace.

## Related projects
`../netclock_buttons_states`, `../I2SoundTest` and `../esp32-arduino-isr-event-queue-rotary-encoder`
are the originals, kept for reference. Do not edit them from here.
