// The radio is only on while scanning or syncing.
// Credentials live in NVS flash. They are never printed or traced.
#include "net_task.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <WiFi.h>
#include <atomic>
#include <esp_sntp.h>
#include <esp_wifi.h>
#include <esp_wps.h>
#include "../bus/bus.h"
#include "../clock/tz_rule.h"
#include "../clock/zones.h"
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

// Sends the current rule of every listed city to the clock. On any failure the
// clock keeps the rules it has; the next sync tries again.
void fetchZoneRules() {
  NetworkClientSecure client;
  client.useBuiltinCACertBundle();  // needs the correct time, so call after NTP
  HTTPClient http;
  http.useHTTP10(true);  // no chunked reply, so the size is known in advance
  http.setConnectTimeout(HTTP_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  if (!http.begin(client, ZONES_URL)) return;
  int size = http.GET() == HTTP_CODE_OK ? http.getSize() : 0;
  String body;
  if (size > 0 && size <= ZONES_MAX_BYTES) body = http.getString();
  http.end();

  // The file is a flat object: "Area/City":"rule",
  for (int i = 0; i < ZONE_COUNT; i++) {
    String key = String("\"") + ZONES[i].name + "\":\"";
    int start = body.indexOf(key);
    if (start < 0) continue;
    start += key.length();
    int end = body.indexOf('"', start);
    if (end < 0) continue;
    String rule = body.substring(start, end);
    TzInfo info;
    if (!parseTz(rule.c_str(), info)) continue;
    Msg msg{};
    msg.type = MSG_ZONE_RULE;
    msg.u.rule.index = i;
    strlcpy(msg.u.rule.rule, rule.c_str(), sizeof(msg.u.rule.rule));
    bus_send(ACT_NET, ACT_CLOCK, msg);
  }
}

// Not configTzTime: that would overwrite TZ, which the clock task owns.
void startSntp() {
  esp_sntp_stop();
  esp_sntp_setoperatingmode(ESP_SNTP_OPMODE_POLL);
  esp_sntp_setservername(0, NTP_SERVER_1);
  esp_sntp_setservername(1, NTP_SERVER_2);
  esp_sntp_init();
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
  startSntp();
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
  if (result == NET_SYNCED) fetchZoneRules();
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
NetStatus connectAndSave(const char* ssid, const char* pass) {
  NetStatus result = connectAndSync(ssid, pass);
  radioOff();
  if (result != NET_WIFI_FAILED) {
    prefs.putString("ssid", ssid);
    prefs.putString("pass", pass);
    schedule(result);
  }
  return result;
}

void tryCredentials(const char* ssid, const char* pass) {
  report(NET_BUSY);
  report(connectAndSave(ssid, pass));
}

// WPS push button. The handler runs in the system event task: it fills wpsNetworks
// and then sets wpsResult, which the net task polls.
enum WpsResult { WPS_PENDING, WPS_OK, WPS_ERROR, WPS_OVERLAPPED };
constexpr uint32_t WPS_LIMIT_MS = 130000;  // a little over the 2 minute WPS window

struct Network { char ssid[33]; char pass[65]; };
Network wpsNetworks[MAX_WPS_AP_CRED];
int wpsCount = 0;
std::atomic<int> wpsResult{ WPS_PENDING };

void copyNetwork(Network& to, const uint8_t* ssid, const uint8_t* pass) {
  to = {};  // the source fields need not be terminated
  memcpy(to.ssid, ssid, sizeof(to.ssid) - 1);
  memcpy(to.pass, pass, sizeof(to.pass) - 1);
}

void onWpsEvent(void*, esp_event_base_t, int32_t id, void* data) {
  if (id == WIFI_EVENT_STA_WPS_ER_SUCCESS) {
    // With several credentials they arrive in the event; with one, the driver
    // has already stored it in the station configuration.
    auto* event = static_cast<wifi_event_sta_wps_er_success_t*>(data);
    wpsCount = 0;
    if (event) {
      for (int i = 0; i < event->ap_cred_cnt && i < MAX_WPS_AP_CRED; i++) {
        copyNetwork(wpsNetworks[wpsCount++], event->ap_cred[i].ssid, event->ap_cred[i].passphrase);
      }
    }
    if (wpsCount == 0) {
      wifi_config_t config = {};
      if (esp_wifi_get_config(WIFI_IF_STA, &config) == ESP_OK) {
        copyNetwork(wpsNetworks[wpsCount++], config.sta.ssid, config.sta.password);
      }
    }
    wpsResult = WPS_OK;
  } else if (id == WIFI_EVENT_STA_WPS_ER_FAILED || id == WIFI_EVENT_STA_WPS_ER_TIMEOUT) {
    wpsResult = WPS_ERROR;
  } else if (id == WIFI_EVENT_STA_WPS_ER_PBC_OVERLAP) {
    wpsResult = WPS_OVERLAPPED;
  }
}

void wps() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  wpsResult = WPS_PENDING;
  esp_event_handler_instance_t handler;
  esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, onWpsEvent, nullptr, &handler);
  esp_wps_config_t config = WPS_CONFIG_INIT_DEFAULT(WPS_TYPE_PBC);
  bool started = esp_wifi_wps_enable(&config) == ESP_OK && esp_wifi_wps_start(0) == ESP_OK;

  bool cancelled = false;
  uint32_t start = millis();
  Msg msg;
  while (started && !cancelled && wpsResult == WPS_PENDING && millis() - start < WPS_LIMIT_MS) {
    // The UI sends WPS_CANCEL before it can ask for anything else.
    cancelled = bus_receive(ACT_NET, msg, pdMS_TO_TICKS(200)) && msg.type == MSG_WPS_CANCEL;
  }
  esp_wifi_wps_disable();
  esp_event_handler_instance_unregister(WIFI_EVENT, ESP_EVENT_ANY_ID, handler);
  WiFi.setAutoReconnect(true);
  radioOff();
  if (cancelled) return;

  if (wpsResult != WPS_OK || wpsCount == 0) {
    report(wpsResult == WPS_OVERLAPPED ? NET_WPS_OVERLAP : NET_WPS_FAILED);
    return;
  }
  report(NET_WPS_CONNECTING);
  NetStatus result = NET_WIFI_FAILED;
  for (int i = 0; i < wpsCount && result == NET_WIFI_FAILED; i++) {
    result = connectAndSave(wpsNetworks[i].ssid, wpsNetworks[i].pass);
  }
  memset(wpsNetworks, 0, sizeof(wpsNetworks));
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
        case MSG_WPS_START: wps(); break;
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
