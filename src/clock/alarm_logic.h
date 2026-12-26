// Alarm state machine, free of hardware calls so it can be tested on a PC.
#pragma once
#include <stdint.h>
#include "../bus/messages.h"

class AlarmLogic {
public:
  uint8_t hour = 7, minute = 0;
  bool enabled = false;

  AlarmState state() const { return state_; }
  // minuteStamp identifies the current calendar minute, so one minute rings only once.
  void update(uint32_t nowMs, bool timeValid, uint8_t h, uint8_t m, uint32_t minuteStamp);
  void snooze(uint32_t nowMs);  // while ringing, or restarts a running snooze
  void stop();                  // ends today's alarm; it stays enabled
  void toggle();
  void set(uint8_t h, uint8_t m);  // also enables
  // Marks the given minute as done, so changing settings does not ring at once.
  void skipMinute(uint32_t minuteStamp) { firedStamp_ = minuteStamp; }
  uint16_t snoozeLeftS(uint32_t nowMs) const;

private:
  AlarmState state_ = ALARM_IDLE;
  uint32_t since_ = 0;  // when the current state began
  uint32_t firedStamp_ = 0;
  void ring(uint32_t nowMs) { state_ = ALARM_RINGING; since_ = nowMs; }
};
