#pragma once

// LilyGO T-Display-S3 (original ST7789 1.9 inch version) LCD wiring.
// These pins follow the official LilyGO board definition.

#include <Arduino.h>

constexpr int16_t DISPLAY_WIDTH  = 320;
constexpr int16_t DISPLAY_HEIGHT = 170;

constexpr int8_t LCD_POWER = 15;
constexpr int8_t LCD_BL    = 38;
constexpr int8_t LCD_DC    = 7;
constexpr int8_t LCD_CS    = 6;
constexpr int8_t LCD_WR    = 8;
constexpr int8_t LCD_RD    = 9;
constexpr int8_t LCD_RST   = 5;
constexpr int8_t LCD_D0    = 39;
constexpr int8_t LCD_D1    = 40;
constexpr int8_t LCD_D2    = 41;
constexpr int8_t LCD_D3    = 42;
constexpr int8_t LCD_D4    = 45;
constexpr int8_t LCD_D5    = 46;
constexpr int8_t LCD_D6    = 47;
constexpr int8_t LCD_D7    = 48;

constexpr int8_t BUTTON_LEFT  = 0;
constexpr int8_t BUTTON_RIGHT = 14;

inline void enableDisplayPower() {
  pinMode(LCD_POWER, OUTPUT);
  digitalWrite(LCD_POWER, HIGH);
  pinMode(LCD_BL, OUTPUT);
  digitalWrite(LCD_BL, HIGH);
}
