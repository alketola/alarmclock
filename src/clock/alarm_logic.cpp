#include "alarm_logic.h"
#include "../config.h"

void AlarmLogic::update(uint32_t nowMs, bool timeValid, uint8_t h, uint8_t m, uint32_t minuteStamp) {
  if (state_ == ALARM_RINGING) {
    if (nowMs - since_ >= RING_LIMIT_MS) state_ = ALARM_IDLE;
  } else if (state_ == ALARM_SNOOZED && nowMs - since_ >= SNOOZE_MS) {
    ring(nowMs);
  } else if (enabled && timeValid && h == hour && m == minute && minuteStamp != firedStamp_) {
    firedStamp_ = minuteStamp;
    ring(nowMs);
  }
}

void AlarmLogic::snooze(uint32_t nowMs) {
  if (state_ == ALARM_IDLE) return;
  state_ = ALARM_SNOOZED;
  since_ = nowMs;
}

void AlarmLogic::stop() {
  state_ = ALARM_IDLE;
}

void AlarmLogic::toggle() {
  enabled = !enabled;
  if (!enabled) stop();
}

void AlarmLogic::set(uint8_t h, uint8_t m) {
  hour = h;
  minute = m;
  enabled = true;
  stop();
}

uint16_t AlarmLogic::snoozeLeftS(uint32_t nowMs) const {
  if (state_ != ALARM_SNOOZED || nowMs - since_ >= SNOOZE_MS) return 0;
  return (SNOOZE_MS - (nowMs - since_)) / 1000;
}
