#pragma once
/*
 * telegram.h
 * Send Telegram messages via Bot API over HTTPS
 * Uses WiFiClientSecure (built-in ESP32 Arduino core)
 */
#include <Arduino.h>
#include <WiFiClientSecure.h>

// Root CA for api.telegram.org (DigiCert Global Root CA)
// Using setInsecure() for simplicity — swap to cert pinning if security matters
inline bool sendTelegram(const char* botToken, const char* chatId,
                          const String& message) {
  if (!botToken[0] || !chatId[0]) {
    Serial.println("[Telegram] Token or ChatID not configured");
    return false;
  }

  if (ESP.getFreeHeap() < 35000) {
    Serial.printf("[Telegram] Low free heap (%u bytes) — skipping SSL alert\n", ESP.getFreeHeap());
    return false;
  }

  WiFiClientSecure client;
  client.setInsecure();   // skip cert verification
  client.setTimeout(8000);

  const char* host = "api.telegram.org";
  if (!client.connect(host, 443)) {
    Serial.println("[Telegram] HTTPS Connection failed");
    return false;
  }

  // Build JSON body for POST to avoid URL encoding bugs with complex markdown
  String payload = "{\"chat_id\":\"" + String(chatId) +
                   "\",\"text\":\"" + message +
                   "\",\"parse_mode\":\"Markdown\"}";

  String path = String("/bot") + botToken + "/sendMessage";

  client.printf("POST %s HTTP/1.1\r\n", path.c_str());
  client.printf("Host: %s\r\n", host);
  client.println("Content-Type: application/json");
  client.printf("Content-Length: %d\r\n", payload.length());
  client.println("Connection: close\r\n");
  client.print(payload);

  // Read response
  unsigned long t = millis();
  while (!client.available() && (millis() - t < 5000)) {
    delay(10);
  }

  String response = "";
  while (client.available()) {
    response += (char)client.read();
  }
  client.stop();

  bool ok = response.indexOf("\"ok\":true") >= 0;
  if (ok) {
    Serial.println("[Telegram] Message sent ✓");
  } else {
    Serial.printf("[Telegram] Response: %s\n", response.substring(0, 150).c_str());
  }
  return ok;
}

// ── Test message ──────────────────────────────────────────────
inline bool sendTelegramTest(const char* botToken, const char* chatId) {
  return sendTelegram(botToken, chatId,
    "✅ *ESP32-BM200 Gateway*\n"
    "การเชื่อมต่อ Telegram สำเร็จ!\n"
    "ระบบพร้อมแจ้งเตือนแบตเตอรี่แล้ว 🔋");
}
