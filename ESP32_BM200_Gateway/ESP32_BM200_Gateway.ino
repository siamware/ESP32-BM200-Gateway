/*
 * ============================================================
 *  ESP32-BM200 Gateway  v1.0
 *  ANCEL BM200 / BM6  →  BLE  →  ESP32  →  Wi-Fi
 *  Output : MQTT (JSON) + Telegram Alert
 *  Config : Built-in Web Portal (http://<IP>)
 *           First boot → AP mode "BM200-Setup"
 * ============================================================
 *
 *  Required Libraries (install via Arduino Library Manager):
 *    - PubSubClient    by Nick O'Leary       (v2.8+)
 *    - ArduinoJson     by Benoit Blanchon    (v7.x)
 *
 *  Board: "ESP32 Dev Module" in Arduino IDE
 *  Partition Scheme: "Default" or "No OTA (Large APP)"
 * ============================================================
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

#include "config.h"
#include "bm6_crypto.h"
#include "telegram.h"
#include "ble_handler.h"
#include "web_portal.h"

// ── Global objects ────────────────────────────────────────────
Preferences     prefs;
AppConfig       cfg;
WebServer       httpServer(80);
WiFiClient      wifiMqtt;
PubSubClient    mqttClient(wifiMqtt);

// ── Shared state (BLE task → main task) ──────────────────────
volatile BatteryData  gBatData;   // default-initialized (values set in config.h)
volatile bool         gNewData   = false;
SemaphoreHandle_t     gDataMutex = nullptr;

// ── Alert cooldown tracker ────────────────────────────────────
unsigned long lastAlertMs = 0;

// ── FreeRTOS task handles ─────────────────────────────────────
TaskHandle_t bleTaskHandle = nullptr;

// ─────────────────────────────────────────────────────────────
void startAPMode();
void reconnectMQTT();
void publishMQTT(BatteryData& bd);

// ─────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println(F("\n=== ESP32-BM200 Gateway v1.0 ==="));

  gDataMutex = xSemaphoreCreateMutex();

  // Load saved NVS values over the local compile-time defaults.
  prefs.begin("bm200cfg", false);
  loadConfig(prefs, cfg);
  prefs.end();

  // ── Decide: AP-config mode or Station mode ──────────────────
  if (strlen(cfg.wifiSSID) == 0) {
    Serial.println(F("[BOOT] No Wi-Fi configured → Starting AP Config Portal"));
    startAPMode();   // blocks forever
    return;
  }

  Serial.printf("[BOOT] Connecting to Wi-Fi: %s\n", cfg.wifiSSID);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(cfg.wifiSSID, cfg.wifiPass);

  unsigned long t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println(F("\n[BOOT] Wi-Fi failed → fallback AP mode"));
    startAPMode();
    return;
  }

  Serial.printf("\n[Wi-Fi] Connected! IP: http://%s\n",
                WiFi.localIP().toString().c_str());

  // ── MQTT setup ──────────────────────────────────────────────
  if (cfg.mqttEnabled) {
    mqttClient.setServer(cfg.mqttBroker, cfg.mqttPort);
    mqttClient.setBufferSize(512);
    mqttClient.setKeepAlive(60);
  }

  // ── Web config portal (STA mode) ────────────────────────────
  setupWebHandlers(httpServer, cfg, prefs, gBatData, gDataMutex, gNewData);
  httpServer.begin();
  Serial.printf("[Web] Config portal: http://%s\n",
                WiFi.localIP().toString().c_str());

  // ── Start BLE task (unpinned, tskNO_AFFINITY for optimal FreeRTOS scheduling) ──
  xTaskCreate(
    bleTask,        // function
    "BLE_Task",     // task name
    32768,          // stack size (32KB for BLE + AES + TLS)
    nullptr,        // parameter
    1,              // priority
    &bleTaskHandle  // handle
  );

  Serial.println(F("[BOOT] Setup complete"));
}

// ─────────────────────────────────────────────────────────────
void loop() {
  httpServer.handleClient();

  // ── Re-connect Wi-Fi automatically in background ────────────

  // ── MQTT Disabled for stability ──────────────────────────────
  /*
  bool mqttReady = cfg.mqttEnabled
                   && strlen(cfg.mqttBroker) > 0
                   && strcmp(cfg.mqttBroker, "192.168.1.100") != 0
                   && bleConnected;
  if (mqttReady) {
    if (!mqttClient.connected()) reconnectMQTT();
    mqttClient.loop();
  }
  */

  // ── Process new battery data ─────────────────────────────────
  if (gNewData) {
    gNewData = false;
    BatteryData bd = BatteryData(gBatData);   // volatile-safe copy

    Serial.printf("[DATA] Voltage:%.2fV  Temp:%d°C  SOC:%d%%  %s  (Heap: %u B)\n",
      bd.voltage, bd.temperature, bd.soc,
      bd.isCharging ? "Charging" : "Discharging",
      ESP.getFreeHeap());

    // Publish MQTT
    if (cfg.mqttEnabled && mqttClient.connected()) {
      publishMQTT(bd);
    }

    // ── Telegram Alert ─────────────────────────────────────────
    if (cfg.telegramEnabled) {
      unsigned long now       = millis();
      unsigned long cooldownMs = (unsigned long)cfg.alertCooldownMin * 60000UL;

      bool lowVolt = (bd.voltage < cfg.voltLowThreshold);
      bool lowSOC  = (bd.soc     < cfg.socLowThreshold);

      if ((lowVolt || lowSOC) && (now - lastAlertMs > cooldownMs)) {
        String msg = "🔋 *BM200 Battery Alert Notification*\n\n";
        msg += "⚡ *Voltage*     : `" + String(bd.voltage, 2) + " V`\n";
        msg += "🌡 *Temperature* : `" + String(bd.temperature) + " °C`\n";
        msg += "📊 *SOC*         : `" + String(bd.soc) + " %`\n";
        msg += bd.isCharging
               ? "🔌 *Status*      : 🔌 กำลังชาร์จ (Charging)\n\n"
               : "🔴 *Status*      : 🔴 ใช้งานอยู่ (Discharging)\n\n";
        if (lowVolt) {
          msg += "⚠️ *คำเตือน: แรงดันต่ำกว่า " + String(cfg.voltLowThreshold, 1) + " V!*\n";
        }
        if (lowSOC) {
          msg += "⚠️ *คำเตือน: SOC ต่ำกว่า " + String(cfg.socLowThreshold) + " %!*";
        }

        if (sendTelegram(cfg.tgBotToken, cfg.tgChatId, msg)) {
          lastAlertMs = now;
        }
      }
    }
  }

  delay(20);
}

// ─────────────────────────────────────────────────────────────
void startAPMode() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP("BM200-Setup", "12345678");
  Serial.println(F("[AP] SSID: BM200-Setup  Pass: 12345678"));
  Serial.println(F("[AP] Config page: http://192.168.4.1"));

  setupWebHandlers(httpServer, cfg, prefs, gBatData, gDataMutex, gNewData);
  httpServer.begin();

  // Block here — only serve config portal in AP mode
  for (;;) {
    httpServer.handleClient();
    delay(2);
  }
}

// ─────────────────────────────────────────────────────────────
void reconnectMQTT() {
  static unsigned long lastTry = 0;
  if (millis() - lastTry < 5000) return;
  lastTry = millis();

  Serial.print(F("[MQTT] Connecting..."));
  if (mqttClient.connect("ESP32-BM200")) {
    Serial.println(F(" Connected"));
  } else {
    Serial.printf(" Failed (rc=%d)\n", mqttClient.state());
  }
}

// ─────────────────────────────────────────────────────────────
void publishMQTT(BatteryData& bd) {
  JsonDocument doc;
  doc["voltage"]     = round(bd.voltage * 100.0) / 100.0;
  doc["temperature"] = bd.temperature;
  doc["soc"]         = bd.soc;
  doc["charging"]    = bd.isCharging;

  char payload[256];
  serializeJson(doc, payload);
  mqttClient.publish(cfg.mqttTopic, payload, true);
  Serial.printf("[MQTT] Published → %s\n", cfg.mqttTopic);
}
