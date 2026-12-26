#include "ui_task.h"
#include "ui.h"
#include "../bus/bus.h"

void uiTask(void*) {
  static Ui ui([](ActorId to, Msg& msg) { bus_send(ACT_UI, to, msg); });
  Msg msg;
  for (;;) {
    if (bus_receive(ACT_UI, msg)) ui.handle(msg);
  }
}
