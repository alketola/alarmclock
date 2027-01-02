// Board wiring and tunable constants. Plain C++ so host tests can include it.
#pragma once
#include <stdint.h>

// LCD (I2C)
constexpr int PIN_LCD_SDA = 21;
constexpr int PIN_LCD_SCL = 22;
constexpr uint8_t LCD_ADDR = 0x27;
constexpr int LCD_COLS = 16;
constexpr int LCD_ROWS = 2;

// Rotary encoder and buttons (all active low)
constexpr int PIN_ENC_CLK = 32;
constexpr int PIN_ENC_DT = 33;
constexpr int PIN_ENC_SW = 35;     // input only, needs the pull-up on the encoder board
constexpr int PIN_BTN_LEFT = 12;   // strapping pin: must not be pulled high at reset
constexpr int PIN_BTN_RIGHT = 15;  // strapping pin
constexpr int ENCODER_DIRECTION = 1;  // set to -1 if clockwise counts down

// MAX98357A amplifier (I2S)
constexpr int PIN_I2S_BCLK = 5;
constexpr int PIN_I2S_LRC = 25;
constexpr int PIN_I2S_DIN = 26;

// Input timing
constexpr uint32_t DEBOUNCE_MS = 30;
constexpr uint32_t HOLD_MS = 1000;
constexpr uint32_t FAST_TURN_US = 25000;  // detents closer than this count as fast
constexpr int FAST_STEP = 5;

// Alarm
constexpr uint32_t SNOOZE_MS = 9UL * 60 * 1000;
constexpr uint32_t RING_LIMIT_MS = 5UL * 60 * 1000;

// Backlight
constexpr uint16_t NIGHTLIGHT_DEFAULT_S = 35;  // how long one input lights a dark display
constexpr uint16_t NIGHTLIGHT_MIN_S = 5;
constexpr uint16_t NIGHTLIGHT_MAX_S = 600;
constexpr uint16_t NIGHTLIGHT_STEP_S = 5;
constexpr uint16_t IDLE_HOME_S = 600;  // any screen returns home after this without input

// Time sync
constexpr const char* NTP_SERVER_1 = "pool.ntp.org";
constexpr const char* NTP_SERVER_2 = "time.google.com";
constexpr uint8_t SYNC_DAYS_DEFAULT = 3;
constexpr uint8_t SYNC_DAYS_MAX = 14;
constexpr uint32_t SYNC_RETRY_MS = 15UL * 60 * 1000;
constexpr uint32_t WIFI_TIMEOUT_MS = 20000;
constexpr uint32_t NTP_TIMEOUT_MS = 15000;

// Time zone rules, fetched after each time sync
constexpr const char* ZONES_URL =
    "https://raw.githubusercontent.com/nayarsystems/posix_tz_db/master/zones.json";
constexpr int ZONES_MAX_BYTES = 32 * 1024;
constexpr int HTTP_TIMEOUT_MS = 10000;

// Message trace on the serial port
constexpr bool TRACE_ENABLED = true;
