// Trace line format:  #T,<seq>,<microseconds>,<S|R|F>,<from>,<to>,<type>
// S = sent, R = received, F = send failed (queue full). Payloads are never logged.
#include "bus.h"
#include <atomic>
#include "../config.h"

namespace {

constexpr int QUEUE_LENGTH = 24;
constexpr int TRACE_LENGTH = 128;

const char* const ACTOR_NAMES[ACT_COUNT] = { "EncoderISR", "Input", "UI", "Display", "Clock", "Net", "Sound" };
const char* const TYPE_NAMES[MSG_TYPE_COUNT] = {
#define X(name) #name,
  MESSAGE_TYPES(X)
#undef X
};

struct TraceRecord {
  uint32_t seq;
  int64_t timeUs;
  char kind;
  ActorId from, to;
  MsgType type;
};

QueueHandle_t queues[ACT_COUNT];
QueueHandle_t traceQueue;
std::atomic<uint32_t> nextSeq{ 1 };
std::atomic<uint32_t> dropped{ 0 };

TraceRecord makeRecord(char kind, ActorId to, const Msg& msg) {
  return { msg.seq, esp_timer_get_time(), kind, msg.from, to, msg.type };
}

void trace(char kind, ActorId to, const Msg& msg) {
  if (!TRACE_ENABLED) return;
  TraceRecord r = makeRecord(kind, to, msg);
  if (xQueueSend(traceQueue, &r, 0) != pdTRUE) dropped++;
}

void traceFromIsr(char kind, ActorId to, const Msg& msg, BaseType_t* woken) {
  if (!TRACE_ENABLED) return;
  TraceRecord r = makeRecord(kind, to, msg);
  if (xQueueSendFromISR(traceQueue, &r, woken) != pdTRUE) dropped++;
}

void traceTask(void*) {
  TraceRecord r;
  uint32_t reported = 0;
  for (;;) {
    if (xQueueReceive(traceQueue, &r, portMAX_DELAY) != pdTRUE) continue;
    Serial.printf("#T,%lu,%lld,%c,%s,%s,%s\n", (unsigned long)r.seq, r.timeUs, r.kind,
                  ACTOR_NAMES[r.from], ACTOR_NAMES[r.to], TYPE_NAMES[r.type]);
    uint32_t d = dropped.load();
    if (d != reported) {
      Serial.printf("#D,%lu\n", (unsigned long)d);
      reported = d;
    }
  }
}

}  // namespace

void bus_init() {
  for (int i = ACT_INPUT; i < ACT_COUNT; i++) {
    queues[i] = xQueueCreate(QUEUE_LENGTH, sizeof(Msg));
    configASSERT(queues[i]);
  }
  traceQueue = xQueueCreate(TRACE_LENGTH, sizeof(TraceRecord));
  configASSERT(traceQueue);
  xTaskCreate(traceTask, "trace", 3072, nullptr, 1, nullptr);
}

// The send is recorded before queuing, so it is always older than its reception.
bool bus_send(ActorId from, ActorId to, Msg& msg, TickType_t wait) {
  msg.from = from;
  msg.seq = nextSeq++;
  trace('S', to, msg);
  if (xQueueSend(queues[to], &msg, wait) == pdTRUE) return true;
  trace('F', to, msg);
  return false;
}

bool bus_send_from_isr(ActorId from, ActorId to, Msg& msg) {
  BaseType_t woken = pdFALSE;
  msg.from = from;
  msg.seq = nextSeq++;
  traceFromIsr('S', to, msg, &woken);
  bool ok = xQueueSendFromISR(queues[to], &msg, &woken) == pdTRUE;
  if (!ok) traceFromIsr('F', to, msg, &woken);
  portYIELD_FROM_ISR(woken);
  return ok;
}

bool bus_receive(ActorId me, Msg& msg, TickType_t wait) {
  if (xQueueReceive(queues[me], &msg, wait) != pdTRUE) return false;
  trace('R', me, msg);
  return true;
}
