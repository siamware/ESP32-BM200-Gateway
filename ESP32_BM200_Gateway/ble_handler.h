#pragma once
/*
 * ble_handler.h  v1.2  — stable BLE Central for ESP32
 *
 * KEY FIX: BLEClient is created ONCE and reused across reconnects.
 * Calling BLEDevice::createClient() repeatedly after failed connects
 * corrupts internal FreeRTOS semaphore state (known ESP32 BLE bug).
 *
 * Strategy:
 *   - Init BLEDevice + createClient() once at task start
 *   - On connection failure: just wait, then retry connect()
 *   - On disconnect: detect via isConnected(), retry connect()
 *   - If unrecoverable (N retries failed): ESP.restart()
 */
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEClient.h>
#include <BLERemoteService.h>
#include <BLERemoteCharacteristic.h>

#include "config.h"
#include "bm6_crypto.h"

// ── Externals ─────────────────────────────────────────────────
extern AppConfig            cfg;
extern volatile BatteryData gBatData;
extern volatile bool        gNewData;
extern SemaphoreHandle_t    gDataMutex;

// ── State ─────────────────────────────────────────────────────
static BLEClient*               bleClient    = nullptr;
static BLERemoteCharacteristic* bleCharWrite = nullptr;
static BLERemoteCharacteristic* bleCharNotif = nullptr;
static volatile bool            bleConnected = false;

inline bool isBleConnected() {
  return bleConnected;
}

// ── BLE Notification callback ─────────────────────────────────
static void onBleNotify(BLERemoteCharacteristic*,
                         uint8_t* pData, size_t length, bool) {
  if (!bleConnected || !pData || length < 16) return;

  uint8_t dec[16] = {0};
  if (!bm6Decrypt(pData, length, dec)) return;

  BatteryData bd;
  if (bm6ParsePacket(dec, bd)) {
    gBatData = bd;
    gNewData = true;
  }
}

// ── BLE disconnect callback ───────────────────────────────────
class BleClientCB : public BLEClientCallbacks {
  void onConnect(BLEClient* pClient) override {
    bleConnected = true;
    Serial.println("[BLE] connected callback");
  }
  void onDisconnect(BLEClient* pClient) override {
    bleConnected = false;
    Serial.println("[BLE] disconnected callback");
  }
};
static BleClientCB bleCB;

// ── One-shot subscribe after connect ──────────────────────────
static bool bleSubscribe() {
  // UUIDs declared locally — avoids static-init order crash
  BLEUUID svcUUID ("0000fff0-0000-1000-8000-00805f9b34fb");
  BLEUUID writeUUID("0000fff3-0000-1000-8000-00805f9b34fb");
  BLEUUID notifUUID("0000fff4-0000-1000-8000-00805f9b34fb");

  BLERemoteService* svc = bleClient->getService(svcUUID);
  if (!svc) { Serial.println("[BLE] Service FFF0 not found"); return false; }

  bleCharWrite = svc->getCharacteristic(writeUUID);
  bleCharNotif = svc->getCharacteristic(notifUUID);
  if (!bleCharWrite || !bleCharNotif) {
    Serial.println("[BLE] Char FFF3/FFF4 not found");
    return false;
  }

  if (bleCharNotif->canNotify()) {
    bleCharNotif->registerForNotify(onBleNotify);
  }

  vTaskDelay(pdMS_TO_TICKS(300));
  bleCharWrite->writeValue(
    const_cast<uint8_t*>(BM6_HANDSHAKE), BM6_HANDSHAKE_LEN, false);
  Serial.println("[BLE] Handshake sent — streaming started");
  return true;
}

// ── BLE FreeRTOS Task (Core 0) ────────────────────────────────
static void bleTask(void*) {
  Serial.println("[BLE Task] Started on Core 0");

  // Let Wi-Fi stack settle before starting BLE
  vTaskDelay(pdMS_TO_TICKS(3000));

  // ── Init BLEDevice ONCE ───────────────────────────────────
  BLEDevice::init("ESP32-BM200");

  int   failCount    = 0;
  const int MAX_FAIL = 5;   // restart after 5 consecutive failures

  unsigned long lastAttemptMs   = 0;
  unsigned long lastKeepAliveMs = 0;
  const unsigned long RETRY_MS  = 20000;   // 20s between retries

  for (;;) {
    // ── Detect disconnection ─────────────────────────────────
    if (bleConnected && !bleClient->isConnected()) {
      Serial.println("[BLE] Connection lost");
      bleConnected  = false;
      bleCharWrite  = nullptr;
      bleCharNotif  = nullptr;
    }

    // ── Connect / reconnect ──────────────────────────────────
    if (!bleConnected) {
      unsigned long now = millis();
      if (now - lastAttemptMs >= RETRY_MS) {
        lastAttemptMs = now;

        if (cfg.bm6MAC[0] == '\0') {
          Serial.println("[BLE] No MAC — set in Web Portal");
        } else {
          Serial.printf("[BLE] Connecting → %s\n", cfg.bm6MAC);
          BLEAddress addr(cfg.bm6MAC);
          if (!bleClient) {
            bleClient = BLEDevice::createClient();
            if (bleClient) bleClient->setClientCallbacks(&bleCB);
          }
            if (bleClient) {
              if (bleClient->connect(addr) && bleSubscribe()) {
                failCount = 0;
                // Block here while connected
                while (bleConnected) {
                  vTaskDelay(pdMS_TO_TICKS(1000));
                }
                Serial.println("[BLE] Disconnected — restarting ESP32 for clean BLE stack");
                vTaskDelay(pdMS_TO_TICKS(1000));
                ESP.restart();
              } else {
                Serial.println("[BLE] Connect or subscribe failed");
                failCount++;
              }
            }

          if (failCount >= 3) {
            Serial.printf("[BLE] %d failures — restarting ESP32\n", failCount);
            vTaskDelay(pdMS_TO_TICKS(1000));
            ESP.restart();
          }
        }
      }
    }



    vTaskDelay(pdMS_TO_TICKS(1000));
  }
}
