// Every message that travels between tasks. Plain C++ so host tests can include it.
#pragma once
#include <stdint.h>

constexpr int SSID_LEN = 32;
constexpr int PASS_LEN = 63;
constexpr int MAX_SCAN = 15;
constexpr int TEXT_COLS = 16;
constexpr int TZ_RULE_LEN = 48;  // POSIX time zone rule, with terminator

enum ActorId : uint8_t {
  ACT_ENCODER_ISR,  // sender only, has no queue
  ACT_INPUT,
  ACT_UI,
  ACT_DISPLAY,
  ACT_CLOCK,
  ACT_NET,
  ACT_SOUND,
  ACT_COUNT
};

// One list, so the enum and the names in the trace cannot drift apart.
#define MESSAGE_TYPES(X) \
  X(ENC_STEP)      /* encoder ISR -> input: turn */ \
  X(TURN)          /* input -> ui: turn */ \
  X(KEY)           /* input -> ui: key */ \
  X(SCREEN)        /* ui -> display: screen */ \
  X(CLOCK_STATE)   /* clock -> ui: clock */ \
  X(SET_ALARM)     /* ui -> clock: time */ \
  X(TOGGLE_ALARM)  /* ui -> clock */ \
  X(SET_TIME)      /* ui -> clock: time */ \
  X(SNOOZE)        /* ui -> clock */ \
  X(STOP_ALARM)    /* ui -> clock */ \
  X(WIFI_SCAN)     /* ui -> net */ \
  X(SCAN_ITEM)     /* net -> ui: scan */ \
  X(SCAN_DONE)     /* net -> ui: scan.index = number of networks */ \
  X(WIFI_SET)      /* ui -> net: wifi */ \
  X(WPS_START)     /* ui -> net */ \
  X(WPS_CANCEL)    /* ui -> net */ \
  X(SYNC_NOW)      /* ui -> net */ \
  X(SET_SYNC_DAYS) /* ui -> net: days */ \
  X(NET_STATUS)    /* net -> ui: status */ \
  X(NET_CONFIG)    /* net -> ui: days */ \
  X(SOUND_START)   /* clock -> sound */ \
  X(SOUND_STOP)    /* clock -> sound */ \
  X(SET_NIGHT)     /* ui -> clock: night */ \
  X(SET_ZONE)      /* ui -> clock: zone */ \
  X(ZONE_RULE)     /* net -> clock: rule */ \
  X(ZONE_OFFSET)   /* clock -> ui: offset */

enum MsgType : uint8_t {
#define X(name) MSG_##name,
  MESSAGE_TYPES(X)
#undef X
  MSG_TYPE_COUNT
};

enum Key : uint8_t { KEY_LEFT, KEY_OK, KEY_RIGHT };
enum AlarmState : uint8_t { ALARM_IDLE, ALARM_RINGING, ALARM_SNOOZED };
enum NetStatus : uint8_t { NET_BUSY, NET_SYNCED, NET_NO_CONFIG, NET_WIFI_FAILED, NET_NTP_FAILED,
  NET_WPS_CONNECTING, NET_WPS_FAILED, NET_WPS_OVERLAP };

// OFF: backlight always on. PROG: off from off-time until on-time, which may cross midnight.
// ON: backlight always off. OFF and PROG keep the values of the earlier bool stored in NVS.
enum NightMode : uint8_t { NIGHTMODE_OFF, NIGHTMODE_PROG, NIGHTMODE_ON };

// AUTO follows the zone's rule. OFF keeps standard time, ON summer time, all year.
enum DstMode : uint8_t { DST_AUTO, DST_OFF, DST_ON };

struct NightConfig {
  NightMode mode;
  uint8_t offHour, offMinute, onHour, onMinute;
  uint16_t lightSeconds;
};

struct ClockState {
  bool timeValid;
  uint8_t hour, minute, second;
  uint8_t day, month, weekday;  // weekday: 0 = Sunday
  uint16_t year;
  uint8_t alarmHour, alarmMinute;
  bool alarmEnabled;
  AlarmState alarm;
  uint16_t snoozeLeftS;
  NightConfig nightConfig;
  bool night;  // true when the backlight should be off
  uint8_t zone;  // index in ZONES
  DstMode dst;
};

struct Screen {
  char line[2][TEXT_COLS + 1];
  bool backlight;
  bool cursor;
  uint8_t cursorCol, cursorRow;
};

struct Msg {
  uint32_t seq;  // set by the bus
  MsgType type;
  ActorId from;  // set by the bus
  union {
    struct { int8_t delta; bool fast; } turn;
    struct { Key key; bool hold; } key;
    ClockState clock;
    Screen screen;
    struct { uint8_t hour, minute; } time;
    struct { uint8_t index; char ssid[SSID_LEN + 1]; } scan;
    struct { char ssid[SSID_LEN + 1]; char pass[PASS_LEN + 1]; } wifi;
    NetStatus status;
    uint8_t days;
    NightConfig night;
    struct { uint8_t index; DstMode dst; } zone;
    struct { uint8_t index; char rule[TZ_RULE_LEN]; } rule;
    struct { uint8_t index; int16_t minutes; } offset;  // standard time, east of UTC
  } u;
};
