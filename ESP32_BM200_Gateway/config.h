#pragma once
#include <Arduino.h>
#include <Preferences.h>

// Local values are generated from the project .env file.
// secrets.h is intentionally excluded from Git.
#if __has_include("secrets.h")
#include "secrets.h"
#endif

// Safe defaults used by clean GitHub checkouts.
#ifndef LOCAL_WIFI_SSID
#define LOCAL_WIFI_SSID ""
#endif
#ifndef LOCAL_WIFI_PASS
#define LOCAL_WIFI_PASS ""
#endif
#ifndef LOCAL_BM6_MAC
#define LOCAL_BM6_MAC ""
#endif
#ifndef LOCAL_MQTT_ENABLED
#define LOCAL_MQTT_ENABLED false
#endif
#ifndef LOCAL_MQTT_BROKER
#define LOCAL_MQTT_BROKER ""
#endif
#ifndef LOCAL_MQTT_PORT
#define LOCAL_MQTT_PORT 1883
#endif
#ifndef LOCAL_MQTT_TOPIC
#define LOCAL_MQTT_TOPIC "home/battery/car"
#endif
#ifndef LOCAL_TELEGRAM_ENABLED
#define LOCAL_TELEGRAM_ENABLED false
#endif
#ifndef LOCAL_TELEGRAM_BOT_TOKEN
#define LOCAL_TELEGRAM_BOT_TOKEN ""
#endif
#ifndef LOCAL_TELEGRAM_CHAT_ID
#define LOCAL_TELEGRAM_CHAT_ID ""
#endif
#ifndef LOCAL_VOLT_LOW_THRESHOLD
#define LOCAL_VOLT_LOW_THRESHOLD 11.8f
#endif
#ifndef LOCAL_SOC_LOW_THRESHOLD
#define LOCAL_SOC_LOW_THRESHOLD 20
#endif
#ifndef LOCAL_ALERT_COOLDOWN_MIN
#define LOCAL_ALERT_COOLDOWN_MIN 30
#endif
#ifndef LOCAL_BLE_READ_INTERVAL_SEC
#define LOCAL_BLE_READ_INTERVAL_SEC 60
#endif

// ── Battery reading struct ────────────────────────────────────
struct __attribute__((aligned(4))) BatteryData {
  float voltage     = 0.0f;
  int32_t temperature = 0;
  int32_t soc         = 0;
  uint32_t isCharging = 0;
  uint32_t valid      = 0;

  // Default constructor
  BatteryData() = default;

  // Copy FROM volatile (used when reading gBatData in main/web task)
  BatteryData(const volatile BatteryData& o)
    : voltage(o.voltage), temperature(o.temperature),
      soc(o.soc), isCharging(o.isCharging), valid(o.valid) {}

  // Assign TO volatile (used when writing gBatData in BLE task)
  volatile BatteryData& operator=(const BatteryData& o) volatile {
    voltage     = o.voltage;
    temperature = o.temperature;
    soc         = o.soc;
    isCharging  = o.isCharging;
    valid       = o.valid;
    return *this;
  }
};

// ── Application configuration ─────────────────────────────────
struct AppConfig {
  // Wi-Fi
  char wifiSSID[64] = LOCAL_WIFI_SSID;
  char wifiPass[64] = LOCAL_WIFI_PASS;

  // BLE target
  char bm6MAC[18] = LOCAL_BM6_MAC;

  // MQTT
  bool mqttEnabled = LOCAL_MQTT_ENABLED;
  char mqttBroker[64] = LOCAL_MQTT_BROKER;
  int mqttPort = LOCAL_MQTT_PORT;
  char mqttTopic[64] = LOCAL_MQTT_TOPIC;

  // Telegram
  bool telegramEnabled = LOCAL_TELEGRAM_ENABLED;
  char tgBotToken[128] = LOCAL_TELEGRAM_BOT_TOKEN;
  char tgChatId[32] = LOCAL_TELEGRAM_CHAT_ID;

  // Alert thresholds
  float voltLowThreshold = LOCAL_VOLT_LOW_THRESHOLD;
  int socLowThreshold = LOCAL_SOC_LOW_THRESHOLD;
  int alertCooldownMin = LOCAL_ALERT_COOLDOWN_MIN;

  // Scan interval
  int bleReadIntervalSec = LOCAL_BLE_READ_INTERVAL_SEC;
};

// ─────────────────────────────────────────────────────────────
inline void loadConfig(Preferences &p, AppConfig &c) {
  // Use struct default values as fallback when NVS is empty
  String v;

  v = p.getString("wSSID", ""); if (v.length()) strlcpy(c.wifiSSID, v.c_str(), sizeof(c.wifiSSID));
  v = p.getString("wPASS", ""); if (v.length()) strlcpy(c.wifiPass, v.c_str(), sizeof(c.wifiPass));
  v = p.getString("bMAC",  ""); if (v.length()) strlcpy(c.bm6MAC,   v.c_str(), sizeof(c.bm6MAC));

  if (p.isKey("mqttEn"))  c.mqttEnabled = p.getBool("mqttEn", false);
  v = p.getString("mqttBrk", ""); if (v.length()) strlcpy(c.mqttBroker, v.c_str(), sizeof(c.mqttBroker));
  if (p.isKey("mqttPrt")) c.mqttPort = p.getInt("mqttPrt", 1883);
  v = p.getString("mqttTop", ""); if (v.length()) strlcpy(c.mqttTopic, v.c_str(), sizeof(c.mqttTopic));

  if (p.isKey("tgEn"))  c.telegramEnabled = p.getBool("tgEn", true);
  v = p.getString("tgTok", ""); if (v.length()) strlcpy(c.tgBotToken, v.c_str(), sizeof(c.tgBotToken));
  v = p.getString("tgCid", ""); if (v.length()) strlcpy(c.tgChatId,   v.c_str(), sizeof(c.tgChatId));

  if (p.isKey("vLow"))  c.voltLowThreshold  = p.getFloat("vLow", 11.8f);
  if (p.isKey("sLow"))  c.socLowThreshold   = p.getInt("sLow",   20);
  if (p.isKey("aCD"))   c.alertCooldownMin  = p.getInt("aCD",    30);
  if (p.isKey("blInt")) c.bleReadIntervalSec= p.getInt("blInt",  60);
}

// ─────────────────────────────────────────────────────────────
inline void saveConfig(Preferences &p, AppConfig &c) {
  p.begin("bm200cfg", false);
  p.putString("wSSID", c.wifiSSID);
  p.putString("wPASS", c.wifiPass);
  p.putString("bMAC", c.bm6MAC);

  p.putBool("mqttEn", c.mqttEnabled);
  p.putString("mqttBrk", c.mqttBroker);
  p.putInt("mqttPrt", c.mqttPort);
  p.putString("mqttTop", c.mqttTopic);

  p.putBool("tgEn", c.telegramEnabled);
  p.putString("tgTok", c.tgBotToken);
  p.putString("tgCid", c.tgChatId);

  p.putFloat("vLow", c.voltLowThreshold);
  p.putInt("sLow", c.socLowThreshold);
  p.putInt("aCD", c.alertCooldownMin);
  p.putInt("blInt", c.bleReadIntervalSec);
  p.end();
}
