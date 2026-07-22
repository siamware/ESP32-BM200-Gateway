#pragma once

#include <Arduino_GFX_Library.h>

#include "assets/bm200_dashboard_bg.h"
#include "board_config.h"
#include "../ESP32_BM200_Gateway/config.h"

namespace display_ui {

constexpr uint16_t COLOR_TEXT      = RGB565_WHITE;
constexpr uint16_t COLOR_MUTED     = RGB565(156, 179, 207);
constexpr uint16_t COLOR_CYAN      = RGB565(51, 218, 255);
constexpr uint16_t COLOR_GREEN     = RGB565(45, 226, 137);
constexpr uint16_t COLOR_ORANGE    = RGB565(255, 167, 73);
constexpr uint16_t COLOR_RED       = RGB565(255, 91, 109);
constexpr uint16_t COLOR_PANEL     = RGB565(5, 13, 27);
constexpr uint16_t COLOR_PANEL_ALT = RGB565(11, 25, 47);

inline void drawLabel(Arduino_GFX& gfx, int16_t x, int16_t y, const char* text,
                      uint16_t color = COLOR_MUTED) {
  gfx.setTextSize(1);
  gfx.setTextColor(color);
  gfx.setCursor(x, y);
  gfx.print(text);
}

inline void drawStatusDot(Arduino_GFX& gfx, int16_t x, bool online,
                          const char* label) {
  const uint16_t color = online ? COLOR_GREEN : COLOR_RED;
  gfx.fillCircle(x, 12, 3, color);
  drawLabel(gfx, x + 7, 8, label, online ? COLOR_MUTED : COLOR_RED);
}

inline void drawBottomMetric(Arduino_GFX& gfx, int16_t x, const char* label,
                             const String& value, uint16_t color) {
  drawLabel(gfx, x, 133, label);
  gfx.setTextSize(2);
  gfx.setTextColor(color);
  gfx.setCursor(x, 146);
  gfx.print(value);
}

inline void renderDashboard(Arduino_GFX& gfx, const BatteryData& battery,
                            bool wifiConnected, bool bleConnected,
                            const IPAddress& ipAddress) {
  gfx.draw16bitRGBBitmap(0, 0, BM200_DASHBOARD_BG, DISPLAY_WIDTH, DISPLAY_HEIGHT);

  drawLabel(gfx, 12, 8, "BM200 GATEWAY", COLOR_CYAN);
  drawStatusDot(gfx, 135, wifiConnected, "WIFI");
  drawStatusDot(gfx, 205, bleConnected, "BLE");

  if (battery.valid) {
    gfx.setTextSize(4);
    gfx.setTextColor(COLOR_CYAN);
    gfx.setCursor(15, 39);
    gfx.print(String(battery.voltage, 2));
    gfx.setTextSize(2);
    gfx.setTextColor(COLOR_MUTED);
    gfx.print(" V");

    drawLabel(gfx, 16, 88, battery.isCharging ? "CHARGING" : "DISCHARGING",
              battery.isCharging ? COLOR_GREEN : COLOR_ORANGE);
    drawBottomMetric(gfx, 43, "SOC", String(battery.soc) + "%", COLOR_GREEN);
    drawBottomMetric(gfx, 132, "TEMP", String(battery.temperature) + "C", COLOR_ORANGE);
    drawBottomMetric(gfx, 220, "STATE", battery.isCharging ? "CHG" : "LOAD",
                     battery.isCharging ? COLOR_GREEN : COLOR_CYAN);
  } else {
    gfx.setTextSize(2);
    gfx.setTextColor(COLOR_TEXT);
    gfx.setCursor(16, 60);
    gfx.print("WAITING FOR BM200");
    drawLabel(gfx, 17, 88, "BLE data will appear here automatically.");
    drawBottomMetric(gfx, 43, "SOC", "--", COLOR_MUTED);
    drawBottomMetric(gfx, 132, "TEMP", "--", COLOR_MUTED);
    drawBottomMetric(gfx, 220, "STATE", "--", COLOR_MUTED);
  }

  if (wifiConnected) {
    drawLabel(gfx, 12, 112, ipAddress.toString().c_str(), COLOR_MUTED);
  } else {
    drawLabel(gfx, 12, 112, "AP setup: 192.168.4.1", COLOR_ORANGE);
  }
}

inline void renderSetup(Arduino_GFX& gfx, const char* title, const char* detail) {
  gfx.draw16bitRGBBitmap(0, 0, BM200_DASHBOARD_BG, DISPLAY_WIDTH, DISPLAY_HEIGHT);
  drawLabel(gfx, 12, 8, "BM200 GATEWAY", COLOR_CYAN);
  gfx.setTextSize(3);
  gfx.setTextColor(COLOR_TEXT);
  gfx.setCursor(15, 52);
  gfx.print(title);
  drawLabel(gfx, 17, 91, detail, COLOR_MUTED);
  drawLabel(gfx, 17, 111, "Open the web portal to configure Wi-Fi and BLE.", COLOR_MUTED);
  drawBottomMetric(gfx, 42, "PORTAL", "WEB", COLOR_CYAN);
  drawBottomMetric(gfx, 150, "BUTTON A", "INFO", COLOR_GREEN);
  drawBottomMetric(gfx, 246, "HOLD B", "RST", COLOR_ORANGE);
}

inline void renderInfo(Arduino_GFX& gfx, const IPAddress& ipAddress, bool bleConnected) {
  gfx.draw16bitRGBBitmap(0, 0, BM200_DASHBOARD_BG, DISPLAY_WIDTH, DISPLAY_HEIGHT);
  drawLabel(gfx, 12, 8, "BM200 GATEWAY", COLOR_CYAN);
  gfx.setTextSize(2);
  gfx.setTextColor(COLOR_TEXT);
  gfx.setCursor(15, 45);
  gfx.print("WEB PORTAL");
  gfx.setTextSize(2);
  gfx.setTextColor(COLOR_CYAN);
  gfx.setCursor(15, 70);
  gfx.print(ipAddress.toString());
  drawLabel(gfx, 16, 101, bleConnected ? "BM200 BLE: CONNECTED" : "BM200 BLE: WAITING",
            bleConnected ? COLOR_GREEN : COLOR_ORANGE);
  drawLabel(gfx, 16, 117, "Button A: return to dashboard", COLOR_MUTED);
}

}  // namespace display_ui
