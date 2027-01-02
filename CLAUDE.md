# CLAUDE.md

ESP32 alarm clock firmware (Arduino framework, FreeRTOS). Wiring, controls and behaviour: README.md.

## Commands
`arduino-cli` is in `~/.local/bin` (copied from the Arduino IDE) and uses the IDE's configuration.

- Build: `arduino-cli --config-file ~/.arduinoIDE/arduino-cli.yaml compile --fqbn esp32:esp32:esp32doit-devkit-v1 .`
- Flash: the same with `upload -p /dev/ttyUSB0` instead of `compile` (compile first)
- Host tests: `tests/run.sh`
- Serial trace: 115200 baud. Opening the port can reset the board.

If the port is busy, it is usually the IDE's Serial Monitor: ask the user to close it.

## Architecture rules
- Tasks communicate only through `bus_send` / `bus_receive` (`src/bus`). No shared globals and no
  direct FreeRTOS queue calls elsewhere. System event callbacks (see WPS in `src/net`) may only set
  data that their own task polls.
- Each piece of hardware has one owning task.
- New message types go in `MESSAGE_TYPES` in `src/bus/messages.h`; the trace names follow from it.
- `src/ui/ui.cpp`, `src/ui/text_entry.h`, `src/clock/alarm_logic.cpp`,
  `src/clock/night_logic.h`, `src/clock/tz_rule.h`,
  `src/clock/zones.h`, `src/config.h` and
  `src/bus/messages.h` stay free of Arduino headers so the host tests can compile them.
  Put menu and alarm behaviour there, with a test.
- Pins and timing constants go in `src/config.h`.

## Gotchas
- A new menu item needs both `MenuItem` and `MENU_LABELS` in `ui.cpp`. The tests open items by
  position (`Rig::open`), so inserting one shifts later indices.
- The LCD is 16 columns; screen lines are cut to fit.
- Waveform generators must stay within -amplitude..+amplitude. Calculate in `int32_t`: an
  `int16_t` overflow wraps silently and can still sound right. No host test covers `src/sound`.
- The net task blocks while connecting. While waiting for WPS it reads its queue only for
  `WPS_CANCEL`, so the UI must send that before asking the net task for anything else.

## Secrets
WiFi credentials live only in NVS. Never put them in source, print them or add them to the trace.

## Testing on hardware
Host tests do not cover interrupts, LCD, WiFi or sound. Say which of these a change needs checked.

## Related projects
`../netclock_buttons_states`, `../I2SoundTest` and `../esp32-arduino-isr-event-queue-rotary-encoder`
are the originals, kept for reference. Do not edit them from here.
