#include "clock_task.h"
#include <Arduino.h>
#include <Preferences.h>
#include <sys/time.h>
#include <time.h>
#include "alarm_logic.h"
#include "night_logic.h"
#include "../bus/bus.h"
#include "../config.h"

namespace {

AlarmLogic alarmLogic;
Preferences prefs;
NightConfig nightConfig = { NIGHTMODE_OFF, 22, 0, 7, 0, NIGHTLIGHT_DEFAULT_S };

tm localNow() {
  time_t now = time(nullptr);
  tm t;
  localtime_r(&now, &t);
  return t;
}

bool isValid(const tm& t) { return t.tm_year + 1900 >= 2025; }

uint32_t stampOf(const tm& t) {
  return (t.tm_year * 366UL + t.tm_yday) * 1440UL + t.tm_hour * 60 + t.tm_min;
}

void saveAlarm() {
  prefs.putUChar("hour", alarmLogic.hour);
  prefs.putUChar("minute", alarmLogic.minute);
  prefs.putBool("enabled", alarmLogic.enabled);
}

void saveNight() {
  prefs.putBytes("night", &nightConfig, sizeof(nightConfig));
}

// Keeps the default if nothing, or something of another size, is stored.
void loadNight() {
  if (prefs.getBytesLength("night") == sizeof(nightConfig)) {
    prefs.getBytes("night", &nightConfig, sizeof(nightConfig));
  }
  if (nightConfig.mode > NIGHTMODE_ON) nightConfig.mode = NIGHTMODE_OFF;
}

// Manual setting: keeps the date if it is known.
void setTimeOfDay(uint8_t hour, uint8_t minute) {
  tm t = localNow();
  if (!isValid(t)) {
    t = tm{};
    t.tm_year = 2026 - 1900;
    t.tm_mday = 1;
  }
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = 0;
  t.tm_isdst = -1;
  timeval tv = { mktime(&t), 0 };
  settimeofday(&tv, nullptr);
}

void publish() {
  tm t = localNow();
  Msg msg{};
  msg.type = MSG_CLOCK_STATE;
  ClockState& s = msg.u.clock;
  s.timeValid = isValid(t);
  s.hour = t.tm_hour;
  s.minute = t.tm_min;
  s.second = t.tm_sec;
  s.day = t.tm_mday;
  s.month = t.tm_mon + 1;
  s.year = t.tm_year + 1900;
  s.weekday = t.tm_wday;
  s.alarmHour = alarmLogic.hour;
  s.alarmMinute = alarmLogic.minute;
  s.alarmEnabled = alarmLogic.enabled;
  s.alarm = alarmLogic.state();
  s.snoozeLeftS = alarmLogic.snoozeLeftS(millis());
  s.nightConfig = nightConfig;
  s.night = isNight(nightConfig, s.timeValid, t.tm_hour, t.tm_min);
  bus_send(ACT_CLOCK, ACT_UI, msg);
}

void sendSound(MsgType type) {
  Msg msg{};
  msg.type = type;
  bus_send(ACT_CLOCK, ACT_SOUND, msg);
}

}  // namespace

void clockTask(void*) {
  setenv("TZ", TIMEZONE, 1);
  tzset();
  prefs.begin("alarm", false);
  alarmLogic.hour = prefs.getUChar("hour", 7);
  alarmLogic.minute = prefs.getUChar("minute", 0);
  alarmLogic.enabled = prefs.getBool("enabled", false);

  loadNight();

  AlarmState sounding = ALARM_IDLE;
  int lastSecond = -1;
  Msg msg;
  for (;;) {
    bool changed = false;
    if (bus_receive(ACT_CLOCK, msg, pdMS_TO_TICKS(100))) {
      changed = true;
      switch (msg.type) {
        case MSG_SET_ALARM:
          alarmLogic.set(msg.u.time.hour, msg.u.time.minute);
          alarmLogic.skipMinute(stampOf(localNow()));
          saveAlarm();
          break;
        case MSG_TOGGLE_ALARM:
          alarmLogic.toggle();
          alarmLogic.skipMinute(stampOf(localNow()));
          saveAlarm();
          break;
        case MSG_SET_TIME:
          setTimeOfDay(msg.u.time.hour, msg.u.time.minute);
          alarmLogic.skipMinute(stampOf(localNow()));
          break;
        case MSG_SET_NIGHT:
          nightConfig = msg.u.night;
          saveNight();
          break;
        case MSG_SNOOZE: alarmLogic.snooze(millis()); break;
        case MSG_STOP_ALARM: alarmLogic.stop(); break;
        default: changed = false; break;
      }
    }

    tm t = localNow();
    alarmLogic.update(millis(), isValid(t), t.tm_hour, t.tm_min, stampOf(t));

    AlarmState state = alarmLogic.state();
    if ((state == ALARM_RINGING) != (sounding == ALARM_RINGING)) {
      sendSound(state == ALARM_RINGING ? MSG_SOUND_START : MSG_SOUND_STOP);
    }
    if (state != sounding) changed = true;
    sounding = state;

    if (changed || t.tm_sec != lastSecond) {
      lastSecond = t.tm_sec;
      publish();
    }
  }
}
