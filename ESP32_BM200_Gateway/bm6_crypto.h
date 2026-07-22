#pragma once
/*
 * bm6_crypto.h
 * AES-128-CBC decryption + BM6 packet parsing
 * Uses mbedTLS (built-in ESP-IDF / ESP32 Arduino core)
 */
#include <Arduino.h>
#include "mbedtls/aes.h"
#include "config.h"

// ── Known AES key (community reverse-engineered) ─────────────
static const uint8_t BM6_AES_KEY[16] = {
  0x6c, 0x65, 0x61, 0x67, 0x65, 0x6e, 0x64,
  0xff, 0xfe, 0x30, 0x31, 0x30, 0x30, 0x30, 0x30, 0x39
};

// ── Handshake command (encrypted, sent to UUID FFF3) ─────────
// This is the pre-encrypted command that triggers notifications
static const uint8_t BM6_HANDSHAKE[] = {
  0x69, 0x7e, 0xa0, 0xb5, 0xd5, 0x4c, 0xf0, 0x24,
  0xe7, 0x94, 0x77, 0x23, 0x55, 0x55, 0x41, 0x14
};
static const size_t BM6_HANDSHAKE_LEN = 16;

static mbedtls_aes_context aes_dec_ctx;
static bool aes_ctx_inited = false;

inline bool bm6Decrypt(const uint8_t* in, size_t len, uint8_t* out) {
  if (len < 16) return false;
  if (!aes_ctx_inited) {
    mbedtls_aes_init(&aes_dec_ctx);
    mbedtls_aes_setkey_dec(&aes_dec_ctx, BM6_AES_KEY, 128);
    aes_ctx_inited = true;
  }
  uint8_t iv[16] = {0};  // IV = 16 null bytes (reset IV per 16-byte block)
  int ret = mbedtls_aes_crypt_cbc(&aes_dec_ctx, MBEDTLS_AES_DECRYPT, 16, iv, in, out);
  return ret == 0;
}

// ── Parse decrypted packet into BatteryData ───────────────────
/*
  Decrypted packet layout (after header d1 55 07):
  Byte 0:    0xd1  (header 1)
  Byte 1:    0x55  (header 2)
  Byte 2:    0x07  (header 3 = data type)
  Byte 3:    flags
  Byte 4-5:  voltage  (uint16 big-endian, unit = 10mV → /100 = V)
  Byte 6:    temperature (raw - 40 = °C)
  Byte 7:    SOC %
  Byte 8:    status bits (bit0 = charging)
  Byte 9-15: reserved / padding
  Byte 4:    Temperature (°C)
  Byte 5:    Status bits (bit0 = charging)
  Byte 6:    SOC %
  Byte 7-8:  Voltage (uint16 big-endian, unit = 10mV → /100 = V)
*/
inline bool bm6ParsePacket(const uint8_t* dec, BatteryData& out) {
  // Check data header
  if (dec[0] != 0xd1 || dec[1] != 0x55 || dec[2] != 0x07) {
    return false;
  }
  // Verified live structure:
  // Byte 4: Temperature (°C)
  // Byte 6: SOC (%)
  // Bytes 7-8: Voltage (uint16 big-endian / 100.0f)
  uint16_t rawVolt = ((uint16_t)dec[7] << 8) | dec[8];
  out.voltage     = rawVolt / 100.0f;
  out.temperature = (int)dec[4];
  out.soc         = (int)dec[6];
  out.isCharging  = (dec[5] & 0x01) != 0;
  out.valid       = true;

  // Sanity check
  if (out.voltage < 5.0f || out.voltage > 30.0f) return false;
  if (out.soc < 0 || out.soc > 100)              return false;
  return true;
}
