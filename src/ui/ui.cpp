#include "ui.h"
#include <stdio.h>
#include <string.h>
#include "../config.h"
#include "../clock/tz_rule.h"

namespace {

enum MenuItem { ITEM_ALARM, ITEM_ALARM_ONOFF, ITEM_WIFI, ITEM_WPS, ITEM_TIME, ITEM_SYNC, ITEM_SYNC_DAYS, ITEM_BACKLIGHT, ITEM_ZONE, ITEM_DST, ITEM_COUNT };
enum NightItem { NIGHT_MODE, NIGHT_OFF_AT, NIGHT_ON_AT, NIGHT_LIGHT_TIME, NIGHT_COUNT };
const char* const MENU_LABELS[ITEM_COUNT] = {
  "Alarm time", "Alarm on/off", "WiFi setup", "WiFi WPS", "Set time", "Sync now", "Sync interval", "Backlight",
  "Time zone", "DST"  // the DST label is replaced by one showing the mode
};
const char* const DST_LABELS[] = { "DST:auto", "DST:off", "DST:on" };
const char* const WEEKDAYS[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
constexpr int NOTICE_SECONDS = 3;

int wrap(int value, int count) { return ((value % count) + count) % count; }
int clamp(int value, int low, int high) { return value < low ? low : value > high ? high : value; }

void copyText(char* dst, size_t size, const char* src) { snprintf(dst, size, "%s", src); }

// Pads or cuts to exactly one LCD line.
void setLine(Screen& s, int row, const char* text) {
  snprintf(s.line[row], sizeof(s.line[row]), "%-16.16s", text);
}

// Two-line window of a list, with a marker on the selected entry.
template <typename Label>
void renderList(Screen& s, int index, int count, Label label) {
  int top = index / 2 * 2;
  for (int row = 0; row < 2 && top + row < count; row++) {
    char buf[40];
    snprintf(buf, sizeof(buf), "%c%s", top + row == index ? '>' : ' ', label(top + row));
    setLine(s, row, buf);
  }
}

// City list entry, for example "+5:30 Kolkata".
void zoneLabel(char* buf, size_t size, int minutes, const char* city) {
  char sign = minutes < 0 ? '-' : '+';
  int m = minutes < 0 ? -minutes : minutes;
  if (m % 60) snprintf(buf, size, "%c%d:%02d %s", sign, m / 60, m % 60, city);
  else snprintf(buf, size, "%c%d %s", sign, m / 60, city);
}

}  // namespace

Ui::Ui(Send send) : send_(send) {
  for (int i = 0; i < ZONE_COUNT; i++) zoneOffset_[i] = standardOffsetMinutes(ZONES[i].rule);
}

void Ui::handle(const Msg& msg) {
  switch (msg.type) {
    case MSG_TURN:
      if (wake()) onTurn(msg.u.turn.delta, msg.u.turn.fast);
      break;
    case MSG_KEY:
      if (wake()) onKey(msg.u.key.key, msg.u.key.hold);
      break;
    case MSG_CLOCK_STATE: onClock(msg.u.clock); break;
    case MSG_NET_STATUS: onNetStatus(msg.u.status); break;
    case MSG_NET_CONFIG: days_ = msg.u.days; break;
    case MSG_ZONE_OFFSET:
      if (msg.u.offset.index < ZONE_COUNT) zoneOffset_[msg.u.offset.index] = msg.u.offset.minutes;
      break;
    case MSG_SCAN_ITEM:
      if (state_ == SCANNING && msg.u.scan.index < MAX_SCAN) {
        copyText(networks_[msg.u.scan.index], sizeof(networks_[0]), msg.u.scan.ssid);
      }
      break;
    case MSG_SCAN_DONE:
      if (state_ == SCANNING) {
        networkCount_ = msg.u.scan.index;
        listIndex_ = 0;
        state_ = WIFI_LIST;
      }
      break;
    default: break;
  }
  render();
}

bool Ui::lit() const {
  return !clock_.night || clock_.alarm == ALARM_RINGING || lightLeftS_ > 0;
}

// Every input restarts both timers. Returns false if the input only turned the light on.
bool Ui::wake() {
  bool wasLit = lit();
  idleS_ = 0;
  lightLeftS_ = clock_.nightConfig.lightSeconds;
  return wasLit;
}

// Leaves whatever is open and discards unsaved input.
void Ui::goHome() {
  if (state_ == WPS_WAIT) command(ACT_NET, MSG_WPS_CANCEL);
  userWaits_ = false;
  entry_.begin(PASS_LEN);
  state_ = HOME;
}

void Ui::onClock(const ClockState& clock) {
  bool startedRinging = clock.alarm == ALARM_RINGING && clock_.alarm != ALARM_RINGING;
  clock_ = clock;
  if (startedRinging) {  // the alarm takes over whatever was open
    if (state_ == WPS_WAIT) command(ACT_NET, MSG_WPS_CANCEL);
    state_ = HOME;
  }

  // Several states can arrive within a second, so count second changes only.
  if (clock.second != lastSecond_) {
    lastSecond_ = clock.second;
    if (state_ == NOTICE && --noticeSeconds_ <= 0) state_ = HOME;
    if (lightLeftS_ > 0) lightLeftS_--;
    if (state_ != HOME && ++idleS_ >= IDLE_HOME_S) goHome();
  }
}

void Ui::onNetStatus(NetStatus status) {
  if (status == NET_BUSY || !userWaits_) return;
  if (state_ == WPS_WAIT) {
    // Only WPS results count here; a background sync may still report.
    if (status == NET_WPS_CONNECTING) {
      state_ = CONNECTING;
      return;
    }
    if (status != NET_WPS_FAILED && status != NET_WPS_OVERLAP) return;
  } else if (status == NET_WPS_CONNECTING) {
    return;
  }
  userWaits_ = false;
  if (state_ != CONNECTING && state_ != WPS_WAIT) return;  // the user has moved on
  switch (status) {
    case NET_SYNCED: notice("Time synced"); break;
    case NET_NO_CONFIG: notice("No WiFi set up", "Use WiFi setup"); break;
    case NET_WIFI_FAILED: notice("WiFi failed", "Check password"); break;
    case NET_NTP_FAILED: notice("Time sync failed"); break;
    case NET_WPS_FAILED: notice("WPS failed", "Try again"); break;
    case NET_WPS_OVERLAP: notice("WPS overlap", "Wait and retry"); break;
    default: break;
  }
}

void Ui::onTurn(int delta, bool fast) {
  if (clock_.alarm == ALARM_RINGING) return;
  int accelerated = fast ? delta * FAST_STEP : delta;
  switch (state_) {
    // In lists, clockwise moves up.
    case MENU: menuIndex_ = clamp(menuIndex_ - delta, 0, ITEM_COUNT - 1); break;
    case WIFI_LIST: listIndex_ = clamp(listIndex_ - delta, 0, networkCount_ + 1); break;
    case NIGHT_MENU: nightIndex_ = clamp(nightIndex_ - delta, 0, NIGHT_COUNT - 1); break;
    case ZONE_LIST: zoneIndex_ = clamp(zoneIndex_ - delta, 0, ZONE_COUNT - 1); break;
    case EDIT_LIGHT_SECONDS:
      editSeconds_ = clamp(editSeconds_ + accelerated * NIGHTLIGHT_STEP_S, NIGHTLIGHT_MIN_S, NIGHTLIGHT_MAX_S);
      break;
    case EDIT_ALARM:
    case EDIT_TIME:
    case EDIT_LIGHT_OFF:
    case EDIT_LIGHT_ON:
      if (editField_ == 0) editHour_ = wrap(editHour_ + delta, 24);
      else editMinute_ = wrap(editMinute_ + accelerated, 60);
      break;
    case EDIT_DAYS: editDays_ = clamp(editDays_ + delta, 1, SYNC_DAYS_MAX); break;
    case ENTER_SSID:
    case ENTER_PASS: entry_.turn(accelerated); break;
    default: break;
  }
}

void Ui::onKey(Key key, bool hold) {
  if (clock_.alarm == ALARM_RINGING) {
    command(ACT_CLOCK, key == KEY_OK ? MSG_SNOOZE : MSG_STOP_ALARM);
    return;
  }

  switch (state_) {
    case HOME:
      if (key == KEY_RIGHT && !hold) openMenu();
      else if (key == KEY_LEFT && clock_.night && clock_.alarm == ALARM_IDLE) lightLeftS_ = 0;
      else if (clock_.alarm == ALARM_SNOOZED) {
        if (key == KEY_OK) command(ACT_CLOCK, MSG_SNOOZE);
        if (key == KEY_LEFT) command(ACT_CLOCK, MSG_STOP_ALARM);
      } else if (key == KEY_OK && hold) {
        command(ACT_CLOCK, MSG_TOGGLE_ALARM);
      }
      break;

    case MENU:
      if (key == KEY_LEFT) state_ = HOME;
      else if (!hold) selectMenuItem();
      break;

    case NIGHT_MENU:
      if (key == KEY_LEFT) state_ = hold ? HOME : MENU;
      else if (!hold) selectNightItem();
      break;

    case ZONE_LIST:
      if (key == KEY_LEFT) {
        state_ = hold ? HOME : MENU;
      } else if (!hold) {
        sendZone(zoneIndex_, clock_.dst);
        state_ = MENU;
      }
      break;

    case EDIT_LIGHT_SECONDS:
      if (key != KEY_LEFT) {
        NightConfig config = clock_.nightConfig;
        config.lightSeconds = editSeconds_;
        sendNight(config);
      }
      state_ = NIGHT_MENU;
      break;

    case EDIT_ALARM:
    case EDIT_TIME:
    case EDIT_LIGHT_OFF:
    case EDIT_LIGHT_ON:
      if (key == KEY_LEFT) {
        bool night = state_ == EDIT_LIGHT_OFF || state_ == EDIT_LIGHT_ON;
        if (hold || editField_ == 0) state_ = night ? NIGHT_MENU : MENU;
        else editField_ = 0;
      } else if (key == KEY_RIGHT) {
        saveEdit();
      } else if (editField_ == 0) {
        editField_ = 1;
      } else {
        saveEdit();
      }
      break;

    case EDIT_DAYS:
      if (key == KEY_LEFT) {
        state_ = MENU;
      } else {
        Msg msg{};
        msg.type = MSG_SET_SYNC_DAYS;
        msg.u.days = editDays_;
        send_(ACT_NET, msg);
        days_ = editDays_;
        state_ = MENU;
      }
      break;

    case SCANNING:
      if (key == KEY_LEFT) state_ = MENU;
      break;

    case WPS_WAIT:
      if (key == KEY_LEFT) {
        command(ACT_NET, MSG_WPS_CANCEL);
        userWaits_ = false;
        state_ = MENU;
      }
      break;

    case WIFI_LIST:
      if (key == KEY_LEFT) state_ = MENU;
      else if (!hold) selectNetwork();
      break;

    case ENTER_SSID:
    case ENTER_PASS:
      if (key == KEY_LEFT) {
        if (hold) state_ = MENU;
        else entry_.erase();
      } else if (key == KEY_OK) {
        if (!hold) entry_.accept();
      } else if (hold) {
        entry_.nextClass();
      } else {
        saveText();
      }
      break;

    case CONNECTING:
    case NOTICE:
      if (key == KEY_LEFT || state_ == NOTICE) state_ = HOME;
      break;
  }
}

void Ui::openMenu() {
  menuIndex_ = 0;
  state_ = MENU;
}

void Ui::selectMenuItem() {
  switch (menuIndex_) {
    case ITEM_ALARM: editTime(EDIT_ALARM, clock_.alarmHour, clock_.alarmMinute); break;
    case ITEM_ALARM_ONOFF:
      command(ACT_CLOCK, MSG_TOGGLE_ALARM);
      state_ = HOME;
      break;
    case ITEM_WIFI: startScan(); break;
    case ITEM_WPS:
      userWaits_ = true;
      state_ = WPS_WAIT;
      command(ACT_NET, MSG_WPS_START);
      break;
    case ITEM_TIME: editTime(EDIT_TIME, clock_.hour, clock_.minute); break;
    case ITEM_SYNC:
      userWaits_ = true;
      state_ = CONNECTING;
      command(ACT_NET, MSG_SYNC_NOW);
      break;
    case ITEM_SYNC_DAYS:
      editDays_ = days_;
      state_ = EDIT_DAYS;
      break;
    case ITEM_BACKLIGHT:
      nightIndex_ = 0;
      state_ = NIGHT_MENU;
      break;
    case ITEM_ZONE:
      zoneIndex_ = clock_.zone < ZONE_COUNT ? clock_.zone : DEFAULT_ZONE;
      state_ = ZONE_LIST;
      break;
    case ITEM_DST:
      sendZone(clock_.zone, static_cast<DstMode>((clock_.dst + 1) % 3));  // auto, off, on
      break;
  }
}

void Ui::editTime(State state, int hour, int minute) {
  editHour_ = hour;
  editMinute_ = minute;
  editField_ = 0;
  state_ = state;
}

void Ui::selectNightItem() {
  NightConfig config = clock_.nightConfig;
  switch (nightIndex_) {
    case NIGHT_MODE:
      config.mode = static_cast<NightMode>((config.mode + 1) % 3);  // off, prog, on
      sendNight(config);
      break;
    case NIGHT_OFF_AT: editTime(EDIT_LIGHT_OFF, config.offHour, config.offMinute); break;
    case NIGHT_ON_AT: editTime(EDIT_LIGHT_ON, config.onHour, config.onMinute); break;
    case NIGHT_LIGHT_TIME:
      editSeconds_ = config.lightSeconds;
      state_ = EDIT_LIGHT_SECONDS;
      break;
  }
}

void Ui::sendNight(const NightConfig& config) {
  clock_.nightConfig = config;  // shown at once; the clock task confirms it
  Msg msg{};
  msg.type = MSG_SET_NIGHT;
  msg.u.night = config;
  send_(ACT_CLOCK, msg);
}

void Ui::sendZone(uint8_t zone, DstMode dst) {
  clock_.zone = zone;  // shown at once; the clock task confirms it
  clock_.dst = dst;
  Msg msg{};
  msg.type = MSG_SET_ZONE;
  msg.u.zone.index = zone;
  msg.u.zone.dst = dst;
  send_(ACT_CLOCK, msg);
}

void Ui::startScan() {
  state_ = SCANNING;
  command(ACT_NET, MSG_WIFI_SCAN);
}

// The list is the scanned networks, then "Other..." and "Rescan".
void Ui::selectNetwork() {
  if (listIndex_ < networkCount_) {
    copyText(ssid_, sizeof(ssid_), networks_[listIndex_]);
    startPassword();
  } else if (listIndex_ == networkCount_) {
    entry_.begin(SSID_LEN);
    state_ = ENTER_SSID;
  } else {
    startScan();
  }
}

void Ui::startPassword() {
  entry_.begin(PASS_LEN);
  state_ = ENTER_PASS;
}

void Ui::saveText() {
  if (state_ == ENTER_SSID) {
    if (entry_.length() == 0) return;
    copyText(ssid_, sizeof(ssid_), entry_.text());
    startPassword();
    return;
  }
  // WPA needs 8 characters; empty means an open network.
  if (entry_.length() > 0 && entry_.length() < 8) return;
  Msg msg{};
  msg.type = MSG_WIFI_SET;
  copyText(msg.u.wifi.ssid, sizeof(msg.u.wifi.ssid), ssid_);
  copyText(msg.u.wifi.pass, sizeof(msg.u.wifi.pass), entry_.text());
  userWaits_ = true;
  state_ = CONNECTING;
  send_(ACT_NET, msg);
  entry_.begin(PASS_LEN);  // do not keep the password around
}

void Ui::saveEdit() {
  if (state_ == EDIT_LIGHT_OFF || state_ == EDIT_LIGHT_ON) {
    NightConfig config = clock_.nightConfig;
    if (state_ == EDIT_LIGHT_OFF) {
      config.offHour = editHour_;
      config.offMinute = editMinute_;
    } else {
      config.onHour = editHour_;
      config.onMinute = editMinute_;
    }
    sendNight(config);
    state_ = NIGHT_MENU;
    return;
  }
  Msg msg{};
  msg.type = state_ == EDIT_ALARM ? MSG_SET_ALARM : MSG_SET_TIME;
  msg.u.time.hour = editHour_;
  msg.u.time.minute = editMinute_;
  send_(ACT_CLOCK, msg);
  state_ = HOME;
}

void Ui::notice(const char* line1, const char* line2) {
  copyText(noticeText_[0], sizeof(noticeText_[0]), line1);
  copyText(noticeText_[1], sizeof(noticeText_[1]), line2);
  noticeSeconds_ = NOTICE_SECONDS;
  state_ = NOTICE;
}

void Ui::command(ActorId to, MsgType type) {
  Msg msg{};
  msg.type = type;
  send_(to, msg);
}

void Ui::renderHome(Screen& s) {
  char time[12] = "--:--", alarm[8] = "", top[40], bottom[40] = "Time not set";
  if (clock_.timeValid) {
    snprintf(time, sizeof(time), "%02d:%02d:%02d", clock_.hour, clock_.minute, clock_.second);
    snprintf(bottom, sizeof(bottom), "%s %02d.%02d.%04d", WEEKDAYS[clock_.weekday % 7],
             clock_.day, clock_.month, clock_.year);
  }
  if (clock_.alarmEnabled) {
    snprintf(alarm, sizeof(alarm), "A%02d:%02d", clock_.alarmHour, clock_.alarmMinute);
  }
  snprintf(top, sizeof(top), "%-10s%6s", time, alarm);
  if (clock_.alarm == ALARM_RINGING) {
    copyText(bottom, sizeof(bottom), "ALARM! push=snz");
  } else if (clock_.alarm == ALARM_SNOOZED) {
    snprintf(bottom, sizeof(bottom), "Snooze %d:%02d", clock_.snoozeLeftS / 60, clock_.snoozeLeftS % 60);
  }
  setLine(s, 0, top);
  setLine(s, 1, bottom);
}

// Builds the screen for the current state and sends it if it changed.
void Ui::render() {
  Screen s;
  memset(&s, 0, sizeof(s));
  setLine(s, 0, "");
  setLine(s, 1, "");
  char buf[40];

  switch (state_) {
    case HOME: renderHome(s); break;
    case MENU: {
      const char* dst = DST_LABELS[clock_.dst];
      renderList(s, menuIndex_, ITEM_COUNT, [dst](int i) { return i == ITEM_DST ? dst : MENU_LABELS[i]; });
      break;
    }
    case ZONE_LIST:
      renderList(s, zoneIndex_, ZONE_COUNT, [this, &buf](int i) -> const char* {
        zoneLabel(buf, sizeof(buf), zoneOffset_[i], ZONES[i].label);
        return buf;
      });
      break;
    case NIGHT_MENU: {
      // No space after the colon: ">Night mode: prog" would not fit on the LCD.
      const char* const modes[] = { "Night mode:off", "Night mode:prog", "Night mode:on" };
      const char* mode = modes[clock_.nightConfig.mode];
      renderList(s, nightIndex_, NIGHT_COUNT, [mode](int i) -> const char* {
        const char* const labels[NIGHT_COUNT] = { mode, "Light off at", "Light on at", "Nightlight time" };
        return labels[i];
      });
      break;
    }
    case EDIT_LIGHT_SECONDS:
      setLine(s, 0, "Nightlight time");
      snprintf(buf, sizeof(buf), "%d seconds", editSeconds_);
      setLine(s, 1, buf);
      break;
    case EDIT_ALARM:
    case EDIT_TIME:
    case EDIT_LIGHT_OFF:
    case EDIT_LIGHT_ON:
      setLine(s, 0, state_ == EDIT_ALARM      ? "Alarm time"
                    : state_ == EDIT_TIME     ? "Set time"
                    : state_ == EDIT_LIGHT_OFF ? "Light off at"
                                               : "Light on at");
      snprintf(buf, sizeof(buf), "%02d:%02d", editHour_, editMinute_);
      setLine(s, 1, buf);
      s.cursor = true;
      s.cursorRow = 1;
      s.cursorCol = editField_ == 0 ? 1 : 4;
      break;
    case EDIT_DAYS:
      setLine(s, 0, "Sync interval");
      snprintf(buf, sizeof(buf), "every %d day%s", editDays_, editDays_ == 1 ? "" : "s");
      setLine(s, 1, buf);
      break;
    case SCANNING: setLine(s, 0, "Scanning WiFi..."); break;
    case WPS_WAIT:
      setLine(s, 0, "Press router WPS");
      setLine(s, 1, "Left=cancel");
      break;
    case WIFI_LIST:
      renderList(s, listIndex_, networkCount_ + 2, [this](int i) -> const char* {
        if (i < networkCount_) return networks_[i];
        return i == networkCount_ ? "Other..." : "Rescan";
      });
      break;
    case ENTER_SSID:
    case ENTER_PASS: {
      snprintf(buf, sizeof(buf), "%-9s%3d/%d", state_ == ENTER_SSID ? "Network" : "Password",
               entry_.length(), entry_.maxLength());
      setLine(s, 0, buf);
      // Show the end of the text followed by the character being chosen.
      int start = entry_.length() > 15 ? entry_.length() - 15 : 0;
      snprintf(buf, sizeof(buf), "%s%c", entry_.text() + start, entry_.candidate());
      setLine(s, 1, buf);
      s.cursor = true;
      s.cursorRow = 1;
      s.cursorCol = entry_.length() - start;
      break;
    }
    case CONNECTING:
      setLine(s, 0, "Connecting...");
      setLine(s, 1, "Left=hide");
      break;
    case NOTICE:
      setLine(s, 0, noticeText_[0]);
      setLine(s, 1, noticeText_[1]);
      break;
  }

  s.backlight = lit();
  if (memcmp(&s, &shown_, sizeof(s)) == 0) return;
  shown_ = s;
  Msg msg{};
  msg.type = MSG_SCREEN;
  msg.u.screen = s;
  send_(ACT_DISPLAY, msg);
}
