#include "input_task.h"
#include <Arduino.h>
#include "../bus/bus.h"
#include "../config.h"

namespace {

// Quadrature decode table, index = previous CLK/DT (2 bits) then current (2 bits).
// Invalid jumps from contact bounce count as 0.
const DRAM_ATTR int8_t ENC_STATES[16] = { 0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0 };

void IRAM_ATTR encoderIsr() {
  static uint8_t history = 3;
  static int8_t quarterSteps = 0;
  history <<= 2;
  if (digitalRead(PIN_ENC_CLK)) history |= 0x02;
  if (digitalRead(PIN_ENC_DT)) history |= 0x01;
  quarterSteps += ENC_STATES[history & 0x0f];
  if (quarterSteps > 3 || quarterSteps < -3) {  // one full detent
    Msg msg{};
    msg.type = MSG_ENC_STEP;
    msg.u.turn.delta = (quarterSteps > 0 ? 1 : -1) * ENCODER_DIRECTION;
    quarterSteps = 0;
    bus_send_from_isr(ACT_ENCODER_ISR, ACT_INPUT, msg);
  }
}

// Debounced button that reports a short press on release, or a hold while still down.
struct Button {
  int pin;
  Key key;
  bool raw = false, down = false, held = false;
  uint32_t changedAt = 0, downAt = 0;

  void poll(uint32_t now) {
    bool reading = digitalRead(pin) == LOW;
    if (reading != raw) {
      raw = reading;
      changedAt = now;
    }
    if (raw != down && now - changedAt >= DEBOUNCE_MS) {
      down = raw;
      if (down) {
        downAt = now;
        held = false;
      } else if (!held) {
        send(false);
      }
    }
    if (down && !held && now - downAt >= HOLD_MS) {
      held = true;
      send(true);
    }
  }

  void send(bool hold) {
    Msg msg{};
    msg.type = MSG_KEY;
    msg.u.key.key = key;
    msg.u.key.hold = hold;
    bus_send(ACT_INPUT, ACT_UI, msg);
  }
};

}  // namespace

void inputTask(void*) {
  Button buttons[] = { { PIN_BTN_LEFT, KEY_LEFT }, { PIN_ENC_SW, KEY_OK }, { PIN_BTN_RIGHT, KEY_RIGHT } };

  pinMode(PIN_BTN_LEFT, INPUT_PULLUP);
  pinMode(PIN_BTN_RIGHT, INPUT_PULLUP);
  pinMode(PIN_ENC_SW, INPUT);
  pinMode(PIN_ENC_CLK, INPUT_PULLUP);
  pinMode(PIN_ENC_DT, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_CLK), encoderIsr, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_DT), encoderIsr, CHANGE);

  int64_t lastStepUs = 0;
  Msg msg;
  for (;;) {
    if (bus_receive(ACT_INPUT, msg, pdMS_TO_TICKS(5)) && msg.type == MSG_ENC_STEP) {
      int64_t now = esp_timer_get_time();
      Msg turn{};
      turn.type = MSG_TURN;
      turn.u.turn.delta = msg.u.turn.delta;
      turn.u.turn.fast = now - lastStepUs < FAST_TURN_US;
      lastStepUs = now;
      bus_send(ACT_INPUT, ACT_UI, turn);
    }
    uint32_t now = millis();
    for (Button& b : buttons) b.poll(now);
  }
}
