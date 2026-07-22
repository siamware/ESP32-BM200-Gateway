/*
 * ESP32 BM200 Gateway for LilyGO T-Display-S3.
 *
 * Uses the same BLE, Wi-Fi, web portal, Telegram and MQTT configuration core
 * as ESP32_BM200_Gateway, with a local 320x170 ST7789 dashboard.
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Arduino_GFX_Library.h>

#include "board_config.h"
#include "../ESP32_BM200_Gateway/config.h"
#include "../ESP32_BM200_Gateway/bm6_crypto.h"
#include "../ESP32_BM200_Gateway/telegram.h"
#include "../ESP32_BM200_Gateway/ble_handler.h"
#include "../ESP32_BM200_Gateway/web_portal.h"
#include "display_ui.h"

Preferences prefs;
AppConfig cfg;
WebServer httpServer(80);
WiFiClient wifiMqtt;
PubSubClient mqttClient(wifiMqtt);

volatile BatteryData gBatData;
volatile bool gNewData = false;
SemaphoreHandle_t gDataMutex = nullptr;
TaskHandle_t bleTaskHandle = nullptr;
unsigned long lastAlertMs = 0;

Arduino_DataBus* displayBus = new Arduino_ESP32LCD8(
    LCD_DC, LCD_CS, LCD_WR, LCD_RD,
    LCD_D0, LCD_D1, LCD_D2, LCD_D3, LCD_D4, LCD_D5, LCD_D6, LCD_D7);
Arduino_GFX* display = new Arduino_ST7789(
    displayBus, LCD_RST, 1 /* landscape */, true /* IPS */,
    170, 320, 35, 0, 35, 0);

BatteryData screenBattery;
bool showNetworkInfo = false;
bool screenDirty = true;
unsigned long lastScreenDrawMs = 0;
unsigned long buttonBPressedMs = 0;

void startAPMode();
void reconnectMQTT();
void publishMQTT(BatteryData& bd);
void handleButtons();
void redrawScreen(bool force = false);

void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println(F("\n=== ESP32-BM200 Gateway | T-Display-S3 ==="));

  enableDisplayPower();
  display->begin();
  display->setRotation(1);
  display_ui::renderSetup(*display, "STARTING", "Preparing Wi-Fi and Bluetooth...");

  pinMode(BUTTON_LEFT, INPUT_PULLUP);
  pinMode(BUTTON_RIGHT, INPUT_PULLUP);
  gDataMutex = xSemaphoreCreateMutex();

  prefs.begin("bm200cfg", false);
  loadConfig(prefs, cfg);
  prefs.end();

  if (strlen(cfg.wifiSSID) == 0) {
    startAPMode();
    return;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(cfg.wifiSSID, cfg.wifiPass);
  display_ui::renderSetup(*display, "CONNECTING", "Joining configured Wi-Fi...");

  const unsigned long startedAt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startedAt < 15000) {
    delay(100);
  }
  if (WiFi.status() != WL_CONNECTED) {
    startAPMode();
    return;
  }

  Serial.printf("[Wi-Fi] Connected: http://%s\n", WiFi.localIP().toString().c_str());
  if (cfg.mqttEnabled) {
    mqttClient.setServer(cfg.mqttBroker, cfg.mqttPort);
    mqttClient.setBufferSize(512);
    mqttClient.setKeepAlive(60);
  }

  setupWebHandlers(httpServer, cfg, prefs, gBatData, gDataMutex);
  httpServer.begin();
  xTaskCreate(bleTask, "BLE_Task", 32768, nullptr, 1, &bleTaskHandle);
  screenDirty = true;
}

void loop() {
  httpServer.handleClient();
  handleButtons();

  if (gNewData) {
    gNewData = false;
    BatteryData data = BatteryData(gBatData);
    screenBattery = data;
    screenDirty = true;

    Serial.printf("[DATA] %.2fV, %dC, %d%%, %s\n", data.voltage, data.temperature,
                  data.soc, data.isCharging ? "charging" : "discharging");
    if (cfg.mqttEnabled && mqttClient.connected()) publishMQTT(data);

    if (cfg.telegramEnabled) {
      const unsigned long now = millis();
      const unsigned long cooldownMs = static_cast<unsigned long>(cfg.alertCooldownMin) * 60000UL;
      const bool lowVoltage = data.voltage < cfg.voltLowThreshold;
      const bool lowSoc = data.soc < cfg.socLowThreshold;
      if ((lowVoltage || lowSoc) && now - lastAlertMs > cooldownMs) {
        String message = "BM200 Battery Alert\nVoltage: " + String(data.voltage, 2) + " V\nSOC: " + String(data.soc) + "%";
        if (sendTelegram(cfg.tgBotToken, cfg.tgChatId, message)) lastAlertMs = now;
      }
    }
  }

  redrawScreen();
  delay(20);
}

void startAPMode() {
  WiFi.mode(WIFI_AP);
  WiFi.softAP("BM200-Setup", "12345678");
  Serial.println(F("[AP] http://192.168.4.1"));
  setupWebHandlers(httpServer, cfg, prefs, gBatData, gDataMutex);
  httpServer.begin();
  display_ui::renderSetup(*display, "SETUP MODE", "Portal: 192.168.4.1");

  for (;;) {
    httpServer.handleClient();
    handleButtons();
    delay(10);
  }
}

void handleButtons() {
  static bool leftWasPressed = false;
  const bool leftPressed = digitalRead(BUTTON_LEFT) == LOW;
  if (leftPressed && !leftWasPressed) {
    showNetworkInfo = !showNetworkInfo;
    screenDirty = true;
  }
  leftWasPressed = leftPressed;

  const bool rightPressed = digitalRead(BUTTON_RIGHT) == LOW;
  if (rightPressed && buttonBPressedMs == 0) buttonBPressedMs = millis();
  if (!rightPressed && buttonBPressedMs != 0) buttonBPressedMs = 0;
  if (buttonBPressedMs != 0 && millis() - buttonBPressedMs >= 2000) {
    display_ui::renderSetup(*display, "RESTARTING", "Button B held for two seconds.");
    delay(300);
    ESP.restart();
  }
}

void redrawScreen(bool force) {
  if (!force && !screenDirty && millis() - lastScreenDrawMs < 1000) return;
  if (showNetworkInfo && WiFi.status() == WL_CONNECTED) {
    display_ui::renderInfo(*display, WiFi.localIP(), isBleConnected());
  } else {
    display_ui::renderDashboard(*display, screenBattery, WiFi.status() == WL_CONNECTED,
                                isBleConnected(), WiFi.localIP());
  }
  screenDirty = false;
  lastScreenDrawMs = millis();
}

void reconnectMQTT() {
  static unsigned long lastTry = 0;
  if (millis() - lastTry < 5000) return;
  lastTry = millis();
  mqttClient.connect("ESP32-BM200-S3");
}

void publishMQTT(BatteryData& data) {
  JsonDocument document;
  document["voltage"] = round(data.voltage * 100.0f) / 100.0f;
  document["temperature"] = data.temperature;
  document["soc"] = data.soc;
  document["charging"] = data.isCharging;
  char payload[256];
  serializeJson(document, payload);
  mqttClient.publish(cfg.mqttTopic, payload, true);
}
