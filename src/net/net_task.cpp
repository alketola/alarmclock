// The radio is only on while scanning or syncing.
// Credentials live in NVS flash. They are never printed or traced.
#include "net_task.h"
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <time.h>
#include "../bus/bus.h"
#include "../config.h"

namespace {

Preferences prefs;
uint8_t syncDays = SYNC_DAYS_DEFAULT;
uint32_t lastAttempt = 0;
uint32_t waitMs = 0;  // delay from lastAttempt to the next automatic sync

void sendUi(Msg& msg) { bus_send(ACT_NET, ACT_UI, msg); }

void report(NetStatus status) {
  Msg msg{};
  msg.type = MSG_NET_STATUS;
  msg.u.status = status;
  sendUi(msg);
}

uint32_t periodMs() { return syncDays * 24UL * 60 * 60 * 1000; }

void radioOff() {
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

NetStatus connectAndSync(const char* ssid, const char* pass) {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass[0] ? pass : nullptr);
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > WIFI_TIMEOUT_MS) return NET_WIFI_FAILED;
    vTaskDelay(pdMS_TO_TICKS(200));
  }
  sntp_set_sync_status(SNTP_SYNC_STATUS_RESET);
  configTzTime(TIMEZONE, NTP_SERVER_1, NTP_SERVER_2);
  NetStatus result = NET_SYNCED;
  start = millis();
  while (sntp_get_sync_status() != SNTP_SYNC_STATUS_COMPLETED) {
    if (millis() - start > NTP_TIMEOUT_MS) {
      result = NET_NTP_FAILED;
      break;
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
  esp_sntp_stop();
  return result;
}

void schedule(NetStatus result) {
  lastAttempt = millis();
  waitMs = result == NET_SYNCED ? periodMs() : SYNC_RETRY_MS;
}

void syncStored() {
  String ssid = prefs.getString("ssid", "");
  if (ssid.length() == 0) {
    report(NET_NO_CONFIG);
    schedule(NET_SYNCED);  // nothing to retry until credentials are entered
    return;
  }
  String pass = prefs.getString("pass", "");
  report(NET_BUSY);
  NetStatus result = connectAndSync(ssid.c_str(), pass.c_str());
  radioOff();
  schedule(result);
  report(result);
}

// New credentials are saved only if the network accepts them.
void tryCredentials(const char* ssid, const char* pass) {
  report(NET_BUSY);
  NetStatus result = connectAndSync(ssid, pass);
  radioOff();
  if (result != NET_WIFI_FAILED) {
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    schedule(result);
  }
  report(result);
}

void scan() {
  WiFi.mode(WIFI_STA);
  int found = WiFi.scanNetworks();
  String seen[MAX_SCAN];
  int count = 0;
  for (int i = 0; i < found && count < MAX_SCAN; i++) {
    String ssid = WiFi.SSID(i);
    bool skip = ssid.length() == 0 || ssid.length() > SSID_LEN;
    for (int j = 0; j < count && !skip; j++) skip = seen[j] == ssid;
    if (skip) continue;
    seen[count] = ssid;
    Msg msg{};
    msg.type = MSG_SCAN_ITEM;
    msg.u.scan.index = count++;
    strlcpy(msg.u.scan.ssid, ssid.c_str(), sizeof(msg.u.scan.ssid));
    sendUi(msg);
  }
  WiFi.scanDelete();
  radioOff();
  Msg done{};
  done.type = MSG_SCAN_DONE;
  done.u.scan.index = count;
  sendUi(done);
}

void publishConfig() {
  Msg msg{};
  msg.type = MSG_NET_CONFIG;
  msg.u.days = syncDays;
  sendUi(msg);
}

}  // namespace

void netTask(void*) {
  WiFi.persistent(false);
  prefs.begin("net", false);
  syncDays = prefs.getUChar("days", SYNC_DAYS_DEFAULT);
  publishConfig();
  syncStored();  // at boot

  Msg msg;
  for (;;) {
    if (bus_receive(ACT_NET, msg, pdMS_TO_TICKS(1000))) {
      switch (msg.type) {
        case MSG_WIFI_SCAN: scan(); break;
        case MSG_WIFI_SET: tryCredentials(msg.u.wifi.ssid, msg.u.wifi.pass); break;
        case MSG_SYNC_NOW: syncStored(); break;
        case MSG_SET_SYNC_DAYS:
          syncDays = msg.u.days;
          prefs.putUChar("days", syncDays);
          if (waitMs != SYNC_RETRY_MS) waitMs = periodMs();
          publishConfig();
          break;
        default: break;
      }
    }
    if (millis() - lastAttempt >= waitMs) syncStored();
  }
}
