// Host tests for the menu, text entry and alarm logic. Run: tests/run.sh
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include <string>
#include <vector>
#include "../src/clock/alarm_logic.h"
#include "../src/clock/night_logic.h"
#include "../src/clock/tz_rule.h"
#include "../src/clock/zones.h"
#include "../src/config.h"
#include "../src/ui/ui.h"

struct Sent { ActorId to; Msg msg; };

struct Rig {
  std::vector<Sent> sent;
  Screen screen{};
  ClockState clock{};
  Ui ui{ [this](ActorId to, Msg& m) {
    if (m.type == MSG_SCREEN) screen = m.u.screen;
    else sent.push_back({ to, m });
  } };

  Rig() {
    clock.timeValid = true;
    clock.hour = 12; clock.minute = 30; clock.day = 22; clock.month = 12; clock.year = 2026;
    clock.weekday = 2; clock.alarmHour = 7;
    tick();
  }
  void tick() {
    clock.second = (clock.second + 1) % 60;
    Msg m{}; m.type = MSG_CLOCK_STATE; m.u.clock = clock; ui.handle(m);
  }
  void key(Key k, bool hold = false) {
    Msg m{}; m.type = MSG_KEY; m.u.key.key = k; m.u.key.hold = hold; ui.handle(m);
  }
  void turn(int d, bool fast = false) {
    Msg m{}; m.type = MSG_TURN; m.u.turn.delta = d; m.u.turn.fast = fast; ui.handle(m);
  }
  void msg(MsgType t) { Msg m{}; m.type = t; ui.handle(m); }
  Msg take(MsgType t) {
    assert(!sent.empty() && sent.back().msg.type == t);
    Msg m = sent.back().msg;
    sent.pop_back();
    return m;
  }
  bool line(int row, const char* prefix) { return strncmp(screen.line[row], prefix, strlen(prefix)) == 0; }
  // Menu entries in order, starting from HOME.
  void open(int item) {
    key(KEY_RIGHT);
    for (int i = 0; i < item; i++) turn(-1);  // counter-clockwise moves down
    key(KEY_OK);
  }
};

static void homeScreen() {
  Rig r;
  assert(r.line(0, "12:30:"));
  assert(r.line(1, "Tue 22.12.2026"));
  r.turn(1); r.key(KEY_LEFT); r.key(KEY_OK);
  assert(r.sent.empty() && r.ui.state() == Ui::HOME);
  r.key(KEY_OK, true);
  r.take(MSG_TOGGLE_ALARM);
  r.key(KEY_RIGHT);
  assert(r.ui.state() == Ui::MENU && r.line(0, ">Alarm time"));
}

static void menuNavigation() {
  Rig r;
  r.key(KEY_RIGHT);
  r.turn(1);  // clockwise = up, already at the top
  assert(r.line(0, ">Alarm time"));
  r.turn(-1);
  assert(r.line(1, ">Alarm on/off"));
  r.turn(1);
  assert(r.line(0, ">Alarm time"));
  r.key(KEY_LEFT);
  assert(r.ui.state() == Ui::HOME);
}

static void alarmRinging() {
  Rig r;
  r.key(KEY_RIGHT);  // ringing must take over an open menu
  r.clock.alarm = ALARM_RINGING;
  r.tick();
  assert(r.ui.state() == Ui::HOME && r.line(1, "ALARM!"));
  r.key(KEY_OK);
  r.take(MSG_SNOOZE);
  r.key(KEY_LEFT);
  r.take(MSG_STOP_ALARM);
  r.key(KEY_RIGHT);
  r.take(MSG_STOP_ALARM);
}

static void snoozed() {
  Rig r;
  r.clock.alarm = ALARM_SNOOZED;
  r.clock.snoozeLeftS = 539;
  r.tick();
  assert(r.line(1, "Snooze 8:59"));
  r.key(KEY_OK);
  r.take(MSG_SNOOZE);
  r.key(KEY_LEFT);
  r.take(MSG_STOP_ALARM);
  r.key(KEY_RIGHT);
  assert(r.ui.state() == Ui::MENU);
}

static void editTimeAndAlarm() {
  Rig r;
  r.open(0);
  assert(r.ui.state() == Ui::EDIT_ALARM);
  r.turn(-1);                 // 07 -> 06
  r.key(KEY_OK);              // next field
  r.turn(-1);                 // 00 -> 59
  r.key(KEY_OK);              // accept on the last field saves
  Msg m = r.take(MSG_SET_ALARM);
  assert(m.u.time.hour == 6 && m.u.time.minute == 59);

  r.open(4);
  r.key(KEY_OK);
  r.turn(1, true);            // fast turn: 30 -> 35
  r.key(KEY_RIGHT);           // save
  m = r.take(MSG_SET_TIME);
  assert(m.u.time.hour == 12 && m.u.time.minute == 35);

  r.open(0);
  r.key(KEY_OK);
  r.key(KEY_LEFT);            // back to hours
  assert(r.ui.state() == Ui::EDIT_ALARM);
  r.key(KEY_LEFT, true);      // cancel
  assert(r.ui.state() == Ui::MENU && r.sent.empty());
}

static void wifiSetup() {
  Rig r;
  r.open(2);
  r.take(MSG_WIFI_SCAN);
  Msg item{}; item.type = MSG_SCAN_ITEM; strcpy(item.u.scan.ssid, "HomeNet"); r.ui.handle(item);
  Msg done{}; done.type = MSG_SCAN_DONE; done.u.scan.index = 1; r.ui.handle(done);
  assert(r.line(0, ">HomeNet") && r.line(1, " Other..."));
  r.key(KEY_OK);
  assert(r.ui.state() == Ui::ENTER_PASS);

  r.key(KEY_RIGHT);                       // nothing typed means open network
  assert(r.take(MSG_WIFI_SET).u.wifi.pass[0] == 0);

  r.key(KEY_LEFT);                        // hide "Connecting"
  r.open(2);
  r.take(MSG_WIFI_SCAN);
  r.ui.handle(done);
  r.key(KEY_OK);
  r.key(KEY_OK);                          // 'a'
  r.key(KEY_RIGHT);                       // too short for WPA: stays
  assert(r.ui.state() == Ui::ENTER_PASS && r.sent.empty());
  r.key(KEY_RIGHT, true);                 // to 'A'
  r.key(KEY_OK);
  r.key(KEY_OK);
  r.key(KEY_LEFT);                        // delete one
  for (int i = 0; i < 6; i++) r.key(KEY_OK);
  r.key(KEY_RIGHT);
  Msg set = r.take(MSG_WIFI_SET);
  assert(std::string(set.u.wifi.pass) == "aAAAAAAA");
  assert(std::string(set.u.wifi.ssid) == "HomeNet");

  Msg status{}; status.type = MSG_NET_STATUS; status.u.status = NET_WIFI_FAILED; r.ui.handle(status);
  assert(r.line(0, "WiFi failed"));
  for (int i = 0; i < 4; i++) r.tick();
  assert(r.ui.state() == Ui::HOME);
}

static void typedNetworkName() {
  Rig r;
  r.open(2);
  Msg done{}; done.type = MSG_SCAN_DONE; done.u.scan.index = 0; r.ui.handle(done);
  assert(r.line(0, ">Other...") && r.line(1, " Rescan"));
  r.key(KEY_OK);
  assert(r.ui.state() == Ui::ENTER_SSID);
  r.key(KEY_RIGHT);                       // empty name is refused
  assert(r.ui.state() == Ui::ENTER_SSID);
  r.turn(1); r.key(KEY_OK);               // 'b'
  r.key(KEY_RIGHT);
  assert(r.ui.state() == Ui::ENTER_PASS);
  r.key(KEY_LEFT, true);
  assert(r.ui.state() == Ui::MENU);
}

static void netStatus(Rig& r, NetStatus status) {
  Msg m{}; m.type = MSG_NET_STATUS; m.u.status = status; r.ui.handle(m);
}

static void wpsSetup() {
  Rig r;
  r.open(3);
  r.take(MSG_WPS_START);
  assert(r.line(0, "Press router WPS"));
  r.key(KEY_OK); r.key(KEY_RIGHT);
  netStatus(r, NET_SYNCED);              // a background sync does not end the wait
  assert(r.ui.state() == Ui::WPS_WAIT);
  netStatus(r, NET_WPS_CONNECTING);
  assert(r.ui.state() == Ui::CONNECTING);
  netStatus(r, NET_SYNCED);
  assert(r.line(0, "Time synced"));

  r.key(KEY_OK);                         // close the notice
  r.open(3);
  r.take(MSG_WPS_START);
  netStatus(r, NET_WPS_FAILED);
  assert(r.line(0, "WPS failed"));

  r.key(KEY_OK);
  r.open(3);
  r.take(MSG_WPS_START);
  r.key(KEY_LEFT);
  r.take(MSG_WPS_CANCEL);
  assert(r.ui.state() == Ui::MENU);

  r.key(KEY_LEFT);
  r.open(3);
  r.take(MSG_WPS_START);
  r.clock.alarm = ALARM_RINGING;         // the alarm cancels WPS
  r.tick();
  r.take(MSG_WPS_CANCEL);
  assert(r.ui.state() == Ui::HOME);
}

static void textEntryLimits() {
  TextEntry t;
  t.begin(3);
  for (int i = 0; i < 10; i++) t.accept();
  assert(t.length() == 3);
  t.turn(-'a' + 0x20);                    // to space
  assert(t.candidate() == ' ');
  t.turn(-1);
  assert(t.candidate() == '~');           // wraps
  t.begin(3);
  t.erase();
  assert(t.length() == 0);
}

static void alarmLogic() {
  AlarmLogic a;
  a.set(7, 0);
  a.update(1000, true, 6, 59, 1);
  assert(a.state() == ALARM_IDLE);
  a.update(2000, true, 7, 0, 2);
  assert(a.state() == ALARM_RINGING);
  a.snooze(3000);
  assert(a.state() == ALARM_SNOOZED && a.snoozeLeftS(3000) == SNOOZE_MS / 1000);
  a.update(3000 + SNOOZE_MS - 1, true, 7, 8, 3);
  assert(a.state() == ALARM_SNOOZED);
  a.update(3000 + SNOOZE_MS, true, 7, 9, 4);
  assert(a.state() == ALARM_RINGING);
  a.update(3000 + SNOOZE_MS + RING_LIMIT_MS, true, 7, 14, 5);
  assert(a.state() == ALARM_IDLE && a.enabled);
  a.update(1, true, 7, 0, 2);             // the same minute does not ring twice
  assert(a.state() == ALARM_IDLE);
  a.update(1, false, 7, 0, 99);           // unknown time never rings
  assert(a.state() == ALARM_IDLE);
  a.update(1, true, 7, 0, 100);
  a.stop();
  assert(a.state() == ALARM_IDLE && a.enabled);
  a.toggle();
  a.update(1, true, 7, 0, 101);
  assert(a.state() == ALARM_IDLE);
}

static void nightTimes() {
  NightConfig c = { NIGHTMODE_PROG, 22, 0, 7, 0, 35 };   // crosses midnight
  assert(!isNight(c, true, 21, 59) && isNight(c, true, 22, 0));
  assert(isNight(c, true, 0, 0) && isNight(c, true, 6, 59) && !isNight(c, true, 7, 0));
  assert(!isNight(c, false, 23, 0));
  c = { NIGHTMODE_PROG, 1, 0, 5, 0, 35 };
  assert(isNight(c, true, 3, 0) && !isNight(c, true, 0, 59) && !isNight(c, true, 5, 0));
  c = { NIGHTMODE_PROG, 8, 0, 8, 0, 35 };
  assert(!isNight(c, true, 8, 0));
  c = { NIGHTMODE_OFF, 22, 0, 7, 0, 35 };
  assert(!isNight(c, true, 23, 0));
  c = { NIGHTMODE_ON, 22, 0, 7, 0, 35 };      // day, night and unknown time
  assert(isNight(c, true, 12, 0) && isNight(c, true, 23, 0) && isNight(c, false, 0, 0));
}

static void night(Rig& r) {
  r.clock.nightConfig = { NIGHTMODE_PROG, 22, 0, 7, 0, 35 };
  r.clock.night = true;
  r.tick();
}

static void nightlight() {
  Rig r;
  assert(r.screen.backlight);
  night(r);
  assert(!r.screen.backlight);
  r.key(KEY_RIGHT);                       // only wakes
  assert(r.screen.backlight && r.ui.state() == Ui::HOME);
  r.key(KEY_RIGHT);
  assert(r.ui.state() == Ui::MENU);
  for (int i = 0; i < 34; i++) r.tick();
  assert(r.screen.backlight);
  r.tick();
  assert(!r.screen.backlight && r.ui.state() == Ui::MENU);  // screen is kept
  r.turn(-1);                             // a turn only wakes too
  assert(r.screen.backlight && r.line(0, ">Alarm time"));

  r.key(KEY_LEFT);                        // home, still lit
  r.key(KEY_LEFT);                        // shortcut: light off at once
  assert(!r.screen.backlight && r.sent.empty());
  r.key(KEY_OK, true);                    // a hold only wakes: alarm not toggled
  assert(r.screen.backlight && r.sent.empty());
}

static void alarmAtNight() {
  Rig r;
  night(r);
  r.clock.alarm = ALARM_RINGING;
  r.tick();
  assert(r.screen.backlight);
  r.key(KEY_OK);                          // acts at once
  r.take(MSG_SNOOZE);
}

static void idleReturnsHome() {
  Rig r;
  r.key(KEY_RIGHT);
  for (int i = 0; i < IDLE_HOME_S - 1; i++) r.tick();
  r.turn(-1);                             // input restarts the timer
  for (int i = 0; i < IDLE_HOME_S - 1; i++) r.tick();
  assert(r.ui.state() == Ui::MENU);
  r.tick();
  assert(r.ui.state() == Ui::HOME && r.sent.empty());
}

static void backlightMenu() {
  Rig r;
  r.clock.nightConfig = { NIGHTMODE_OFF, 22, 0, 7, 0, 35 };
  r.tick();
  r.open(7);
  assert(r.ui.state() == Ui::NIGHT_MENU && r.line(0, ">Night mode:off"));
  r.key(KEY_OK);
  assert(r.take(MSG_SET_NIGHT).u.night.mode == NIGHTMODE_PROG && r.line(0, ">Night mode:prog"));
  r.key(KEY_OK);
  assert(r.take(MSG_SET_NIGHT).u.night.mode == NIGHTMODE_ON && r.line(0, ">Night mode:on"));
  r.key(KEY_OK);
  assert(r.take(MSG_SET_NIGHT).u.night.mode == NIGHTMODE_OFF && r.line(0, ">Night mode:off"));

  r.turn(-1); r.key(KEY_OK);              // light off at
  r.turn(1); r.key(KEY_OK); r.turn(1); r.key(KEY_OK);
  NightConfig c = r.take(MSG_SET_NIGHT).u.night;
  assert(c.offHour == 23 && c.offMinute == 1 && r.ui.state() == Ui::NIGHT_MENU);

  r.turn(-1); r.key(KEY_OK); r.turn(-1); r.key(KEY_RIGHT);  // light on at
  c = r.take(MSG_SET_NIGHT).u.night;
  assert(c.onHour == 6 && c.onMinute == 0 && c.offHour == 23);

  r.turn(-1); r.key(KEY_OK);              // nightlight time
  r.turn(1); r.key(KEY_OK);
  assert(r.take(MSG_SET_NIGHT).u.night.lightSeconds == 40);
  r.key(KEY_OK);
  for (int i = 0; i < 40; i++) r.turn(-1, true);
  r.key(KEY_OK);
  assert(r.take(MSG_SET_NIGHT).u.night.lightSeconds == NIGHTLIGHT_MIN_S);
  r.key(KEY_OK);
  for (int i = 0; i < 40; i++) r.turn(1, true);
  r.key(KEY_OK);
  assert(r.take(MSG_SET_NIGHT).u.night.lightSeconds == NIGHTLIGHT_MAX_S);

  r.key(KEY_LEFT);
  assert(r.ui.state() == Ui::MENU && r.line(1, ">Backlight"));
}

// UTC offset in minutes that the PC's C library gives for a TZ string.
static int offsetAt(const char* tz, int month) {
  setenv("TZ", tz, 1);
  tzset();
  tm utc{};
  utc.tm_year = 2027 - 1900;
  utc.tm_mon = month - 1;
  utc.tm_mday = 15;
  utc.tm_hour = 12;
  time_t at = timegm(&utc);
  tm local;
  localtime_r(&at, &local);
  return local.tm_gmtoff / 60;
}

static void tzRules() {
  struct Case { const char* city; int january, july, standard, summer; };
  const Case cases[] = {
    { "Madrid", 60, 120, 60, 120 },
    { "Dublin", 0, 60, 0, 60 },          // negative DST in the rule
    { "Sydney", 660, 600, 600, 660 },    // southern hemisphere
    { "Kathmandu", 345, 345, 345, 345 },
    { "Tokyo", 540, 540, 540, 540 },
    { "St Johns", -210, -150, -210, -150 },
  };
  for (const Case& c : cases) {
    int i = findZone(c.city);
    assert(i >= 0);
    const char* rule = ZONES[i].rule;
    char tz[TZ_RULE_LEN];
    assert(tzString(rule, DST_AUTO, tz, sizeof(tz)));
    assert(offsetAt(tz, 1) == c.january && offsetAt(tz, 7) == c.july);
    assert(tzString(rule, DST_OFF, tz, sizeof(tz)));
    assert(offsetAt(tz, 1) == c.standard && offsetAt(tz, 7) == c.standard);
    assert(tzString(rule, DST_ON, tz, sizeof(tz)));
    assert(offsetAt(tz, 1) == c.summer && offsetAt(tz, 7) == c.summer);
    assert(standardOffsetMinutes(rule) == c.standard);
  }
  TzInfo info;
  for (const char* bad : { "", "CET", "C-1", "<+03-3", "CET-1CEST", "CET-1CEST,M3.5.0",
                           "CET-99", "CET-1 ", "CET-1CEST,M3.5.0,M10.5.0/3,x", "<!DOCTYPE html>",
                           "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA0" }) {
    assert(!parseTz(bad, info));
  }
}

static void zoneTable() {
  for (int i = 0; i < ZONE_COUNT; i++) {
    TzInfo info;
    assert(parseTz(ZONES[i].rule, info));
    assert(findZone(ZONES[i].label) == i);  // unique, and usable as an NVS key:
    assert(strlen(ZONES[i].label) <= 15);
    Rig r;
    r.clock.zone = i;
    r.tick();
    r.open(8);
    int row = i % 2;
    assert(r.screen.line[row][0] == '>');
    assert(strstr(r.screen.line[row], ZONES[i].label));  // offset and city are not cut
  }
}

static void zoneMenu() {
  Rig r;
  r.clock.zone = findZone("Madrid");
  r.tick();
  r.open(8);
  assert(r.ui.state() == Ui::ZONE_LIST);
  r.key(KEY_LEFT);
  assert(r.ui.state() == Ui::MENU && r.sent.empty());
  r.key(KEY_LEFT);

  r.open(8);
  r.turn(-1); r.key(KEY_OK);
  Msg m = r.take(MSG_SET_ZONE);
  assert(m.u.zone.index == findZone("Madrid") + 1 && m.u.zone.dst == DST_AUTO);
  assert(r.ui.state() == Ui::MENU);

  Msg offset{}; offset.type = MSG_ZONE_OFFSET;
  offset.u.offset.index = 0; offset.u.offset.minutes = -570;
  r.ui.handle(offset);
  r.clock.zone = 0;
  r.tick();
  r.key(KEY_LEFT);
  r.open(8);
  assert(r.line(0, ">-9:30 "));

  r.key(KEY_LEFT);
  r.key(KEY_LEFT);
  r.open(9);
  assert(r.take(MSG_SET_ZONE).u.zone.dst == DST_OFF && r.line(1, ">DST:off"));
  r.key(KEY_OK);
  assert(r.take(MSG_SET_ZONE).u.zone.dst == DST_ON && r.line(1, ">DST:on"));
  r.key(KEY_OK);
  assert(r.take(MSG_SET_ZONE).u.zone.dst == DST_AUTO && r.line(1, ">DST:auto"));
}

int main() {
  tzRules(); zoneTable(); zoneMenu();
  homeScreen(); menuNavigation(); alarmRinging(); snoozed(); editTimeAndAlarm();
  wifiSetup(); typedNetworkName(); wpsSetup(); textEntryLimits(); alarmLogic();
  nightTimes(); nightlight(); alarmAtNight(); idleReturnsHome(); backlightMenu();
  puts("logic tests passed");
}
