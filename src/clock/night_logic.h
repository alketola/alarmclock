// Decides whether it is night, i.e. the backlight should be off. Free of hardware calls so it can be tested on a PC.
#pragma once
#include "../bus/messages.h"

inline bool isNight(const NightConfig& c, bool timeValid, int hour, int minute) {
  if (c.mode == NIGHTMODE_ON) return true;
  if (c.mode != NIGHTMODE_PROG || !timeValid) return false;  // unknown time keeps the light on
  int now = hour * 60 + minute;
  int off = c.offHour * 60 + c.offMinute;
  int on = c.onHour * 60 + c.onMinute;
  if (off <= on) return now >= off && now < on;  // equal times: never night
  return now >= off || now < on;                 // crosses midnight
}
