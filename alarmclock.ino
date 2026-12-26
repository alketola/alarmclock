// ESP32 alarm clock. Each task owns one thing and talks to the others only
// through the message bus (src/bus).
#include "src/bus/bus.h"
#include "src/clock/clock_task.h"
#include "src/display/display_task.h"
#include "src/input/input_task.h"
#include "src/net/net_task.h"
#include "src/sound/sound_task.h"
#include "src/ui/ui_task.h"

void setup() {
  Serial.begin(115200);
  bus_init();
  // name, stack bytes, priority
  xTaskCreate(displayTask, "display", 4096, nullptr, 2, nullptr);
  xTaskCreate(uiTask, "ui", 6144, nullptr, 3, nullptr);
  xTaskCreate(clockTask, "clock", 4096, nullptr, 3, nullptr);
  xTaskCreate(inputTask, "input", 4096, nullptr, 4, nullptr);
  xTaskCreate(soundTask, "sound", 4096, nullptr, 3, nullptr);
  xTaskCreate(netTask, "net", 8192, nullptr, 2, nullptr);
}

void loop() {
  vTaskDelete(nullptr);  // everything runs in the tasks
}
