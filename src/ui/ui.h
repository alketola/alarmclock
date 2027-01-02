// Menu state machine. Takes messages in, sends messages out; no hardware calls.
#pragma once
#include <functional>
#include "text_entry.h"
#include "../bus/messages.h"
#include "../clock/zones.h"

class Ui {
public:
  using Send = std::function<void(ActorId to, Msg& msg)>;
  explicit Ui(Send send);

  void handle(const Msg& msg);

  enum State {
    HOME, MENU, EDIT_ALARM, EDIT_TIME, EDIT_DAYS,
    NIGHT_MENU, EDIT_LIGHT_OFF, EDIT_LIGHT_ON, EDIT_LIGHT_SECONDS,
    ZONE_LIST, SCANNING, WPS_WAIT, WIFI_LIST, ENTER_SSID, ENTER_PASS, CONNECTING, NOTICE
  };
  State state() const { return state_; }

private:
  void onTurn(int delta, bool fast);
  void onKey(Key key, bool hold);
  void onClock(const ClockState& clock);
  void onNetStatus(NetStatus status);

  void openMenu();
  bool lit() const;
  bool wake();
  void goHome();
  void selectNightItem();
  void editTime(State state, int hour, int minute);
  void sendNight(const NightConfig& config);
  void selectMenuItem();
  void startScan();
  void sendZone(uint8_t zone, DstMode dst);
  void selectNetwork();
  void startPassword();
  void saveText();
  void saveEdit();
  void notice(const char* line1, const char* line2 = "");
  void command(ActorId to, MsgType type);

  void render();
  void renderHome(Screen& s);

  Send send_;
  State state_ = HOME;
  ClockState clock_{};
  Screen shown_{};
  int menuIndex_ = 0;

  int editHour_ = 0, editMinute_ = 0, editField_ = 0;
  int days_ = 3, editDays_ = 3;
  int nightIndex_ = 0, editSeconds_ = 0;
  int zoneIndex_ = 0;
  int16_t zoneOffset_[ZONE_COUNT] = {};  // standard time, minutes east of UTC
  int lightLeftS_ = 0;  // nightlight time remaining
  int idleS_ = 0;       // since the last input

  char networks_[MAX_SCAN][SSID_LEN + 1] = {};
  int networkCount_ = 0, listIndex_ = 0;
  char ssid_[SSID_LEN + 1] = "";
  TextEntry entry_;

  bool userWaits_ = false;  // show the result of a sync the user asked for
  int noticeSeconds_ = 0;
  uint8_t lastSecond_ = 0xFF;
  char noticeText_[2][TEXT_COLS + 1] = {};
};
