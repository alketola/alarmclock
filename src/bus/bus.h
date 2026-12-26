// Thin wrapper over FreeRTOS queues that records every message.
// One queue per actor. Messages are copied, so no memory is shared between tasks.
#pragma once
#include <Arduino.h>
#include "messages.h"

void bus_init();  // create the queues and the trace task; call before any other task starts
bool bus_send(ActorId from, ActorId to, Msg& msg, TickType_t wait = pdMS_TO_TICKS(100));
bool bus_send_from_isr(ActorId from, ActorId to, Msg& msg);
bool bus_receive(ActorId me, Msg& msg, TickType_t wait = portMAX_DELAY);
