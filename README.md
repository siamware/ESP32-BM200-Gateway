# ESP32-BM200 Gateway

อ่านค่าแบตเตอรี่จาก **ANCEL BM200 / BM6** ผ่าน BLE แล้วส่งผ่าน Wi-Fi ไปยัง MQTT และ **Telegram Alert**
ตั้งค่าทุกอย่างได้บน **Web Portal ในตัว ESP32** ไม่ต้อง compile ใหม่

---

## โครงสร้างไฟล์

```
ESP32_BM200_Gateway/
├── ESP32_BM200_Gateway.ino   ← Main sketch (entry point)
├── config.h                  ← Config struct + NVS Preferences load/save
├── bm6_crypto.h              ← AES-128-CBC decrypt + BM6 packet parser
├── ble_handler.h             ← BLE Central task (Core 0, FreeRTOS)
├── telegram.h                ← Telegram Bot API over HTTPS
└── web_portal.h              ← Built-in HTTP config portal (dark-mode UI)

T-Display-S3/
├── T-Display-S3.ino          ← Firmware for LilyGO T-Display-S3
├── board_config.h            ← LCD, backlight and button pin mapping
├── display_ui.h              ← Local 320×170 battery dashboard
└── assets/                   ← Background PNG + RGB565 header in flash
```

---

## Libraries ที่ต้องติดตั้ง (Arduino Library Manager)

| Library | Author | Version |
|---------|--------|---------|
| PubSubClient | Nick O'Leary | 2.8+ |
| ArduinoJson | Benoit Blanchon | 7.x |
| GFX Library for Arduino | Moon On Our Nation | 1.6.7+ (T-Display-S3 only) |

ที่เหลือ **built-in** ใน ESP32 Arduino Core:
- `BLEDevice`, `BLEScan`, `BLEClient` — BLE
- `WebServer` — HTTP server
- `Preferences` — NVS flash storage
- `WiFiClientSecure` — HTTPS
- `mbedtls/aes.h` — AES decryption

---

## การตั้งค่าเฉพาะเครื่อง (`.env`)

ข้อมูล Wi-Fi, BLE MAC, Telegram และ MQTT ไม่ได้เก็บไว้ใน source code ที่นำขึ้น GitHub

1. คัดลอก `.env.example` เป็น `.env`
2. ใส่ค่าจริงของเครื่องใน `.env`
3. สร้าง header สำหรับ Arduino ก่อน compile:

```powershell
python .\generate_secrets.py
```

คำสั่งจะสร้าง `ESP32_BM200_Gateway/secrets.h` ซึ่ง Arduino ใช้เป็นค่าเริ่มต้นตอน compile
ทั้ง `.env` และ `secrets.h` ถูก `.gitignore` ไว้และต้องไม่ commit

เครื่องมือ `bm_scanner.py` และ `telegram_tester.py` อ่านค่าจาก `.env` โดยตรง

---

## Web Portal

- `/` เป็นหน้า Dashboard สำหรับดูแรงดัน, SOC, อุณหภูมิ และสถานะ Wi-Fi/BLE
- `/settings` เป็นหน้าตั้งค่า ซึ่งเปิดจากปุ่ม **ตั้งค่า** บน Dashboard
- หลังบันทึก ระบบจะ restart และกลับมาที่ Dashboard โดยอัตโนมัติ
- ปุ่ม **รีสตาร์ตอุปกรณ์** ไม่ลบการตั้งค่า
- Factory Reset อยู่ในส่วน `พื้นที่อันตราย` ของหน้า Settings และต้องพิมพ์ `RESET` เพื่อยืนยัน
- API การตั้งค่าไม่ส่ง Wi-Fi password, Telegram Bot Token หรือ Chat ID กลับไปยัง browser

หากยังไม่มี Wi-Fi และ BLE MAC ระบบจะส่งผู้ใช้ไปหน้า `/settings` อัตโนมัติ

### ภาพหน้า Dashboard จากอุปกรณ์จริง

![ESP32-BM200 Dashboard แสดงข้อมูล BM200 ผ่าน BLE](docs/images/esp32-bm200-dashboard.png)

---

## ฮาร์ดแวร์ที่ทดสอบแล้ว

เฟิร์มแวร์นี้ได้รับการ compile, upload และทดสอบกับอุปกรณ์จริงดังนี้:

| อุปกรณ์ | รุ่น / รายละเอียด | ผลทดสอบ |
|---|---|---|
| บอร์ดหลัก | **ESP32-WROOM-32** (ESP32-D0WD-V3, Dual Core, Wi-Fi + Bluetooth) | Upload และทำงานผ่าน USB-to-Serial CH340 ได้ |
| Bluetooth Battery Monitor | **ANCEL BM200** | เชื่อมต่อ BLE, ถอดรหัสข้อมูล และอ่าน Voltage / Temperature / SOC / Charging status ได้ |

ค่าที่อ่านได้จากการทดสอบจริงของ BM200: แรงดันประมาณ `13.06–13.07 V`, อุณหภูมิ `25–26 °C`, SOC `100%` และสถานะ `Discharging`

## LilyGO T-Display-S3

มีเฟิร์มแวร์สำหรับ **LilyGO T-Display-S3** แยกอยู่ใน [T-Display-S3](T-Display-S3/) ใช้แกน Gateway เดียวกัน แต่เพิ่ม Dashboard บนจอ ST7789 ขนาด 320×170 พร้อมภาพพื้นหลัง RGB565 จาก flash, ปุ่มดู IP ของ Web Portal และปุ่ม Restart

### ภาพทดสอบจากบอร์ดจริง

![LilyGO T-Display-S3 แสดงข้อมูล BM200 ผ่าน BLE](docs/images/t-display-s3-bm200-live-dashboard.jpg)

ภาพนี้ยืนยันการทำงานจริงของ Dashboard: เชื่อม Wi-Fi และ BLE แล้วแสดงแรงดัน `13.04 V`, SOC `100%`, อุณหภูมิ `25°C` และสถานะ `LOAD` จาก BM200

ให้ตั้งค่า `Flash Size: 16MB`, `Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS)` และ `PSRAM: OPI PSRAM` ก่อน Upload รายละเอียดอยู่ใน [T-Display-S3/README.md](T-Display-S3/README.md)

---

## Board Settings (Arduino IDE)

```
Board           : ESP32 Dev Module
Upload Speed    : 921600
CPU Frequency   : 240 MHz (WiFi/BT)
Flash Mode      : QIO
Partition Scheme: Default 4MB with spiffs
```

---

## การใช้งาน (First-time Setup)

### 1. Flash firmware ขึ้น ESP32

Compile และ upload ผ่าน Arduino IDE

### 2. First Boot → AP Mode

ESP32 จะสร้าง Wi-Fi AP ชื่อ **`BM200-Setup`**
Password: **`12345678`**

เชื่อมต่อจากมือถือหรือ PC แล้วเปิด **http://192.168.4.1**

### 3. ตั้งค่าบน Web Portal

| ส่วน | รายการ |
|-----|--------|
| 📶 Wi-Fi | SSID + Password เครือข่ายบ้าน |
| 🦷 BLE | MAC Address ของ BM200/BM6 |
| ✈️ Telegram | Bot Token + Chat ID |
| ⚠️ Alert | Voltage threshold, SOC threshold, Cooldown |
| 📡 MQTT | Broker IP, Port, Topic (ตัวเลือก) |

### 4. บันทึก & Restart

กด **"บันทึก & Restart"** → ESP32 จะ reboot แล้วเชื่อมต่อ Wi-Fi บ้านอัตโนมัติ

### 5. เข้า Config Portal ครั้งต่อไป

เปิด browser → `http://<IP ของ ESP32>` (ดู IP จาก Serial Monitor หรือ Router DHCP list)

---

## หา MAC Address ของ BM200/BM6

ใช้แอป **nRF Connect for Mobile**:
1. เปิด Scan
2. หาอุปกรณ์ชื่อ `BM6` หรือ `BM-6` หรือ `ANCEL...`
3. Copy MAC Address (รูปแบบ `AA:BB:CC:DD:EE:FF`)

---

## หา Telegram Bot Token + Chat ID

**Bot Token:**
1. เปิด Telegram → ค้นหา `@BotFather`
2. พิมพ์ `/newbot`
3. ตั้งชื่อ Bot → copy **Token** ที่ได้

**Chat ID:**
1. ค้นหา `@userinfobot` หรือ `@getmyid_bot`
2. กด Start → ระบบจะตอบ Chat ID ของคุณ
3. สำหรับ Group: เพิ่ม Bot เข้า Group แล้วส่งข้อความ
   Chat ID ของ Group จะขึ้นต้นด้วย `-100...`

---

## ข้อมูลที่ส่ง

### Telegram Alert (เมื่อแบตต่ำ)
```
🔋 BM200 Battery Alert!

⚡ Voltage : 11.65 V
🌡 Temp    : 28 °C
📊 SOC     : 15 %
🔴 Status  : Discharging

⚠️ แรงดันต่ำกว่า 11.8 V!
⚠️ SOC ต่ำกว่า 20 %!
```

### MQTT JSON Payload
```json
{
  "voltage": 12.45,
  "temperature": 27,
  "soc": 85,
  "charging": false
}
```

---

## สถาปัตยกรรม (Dual-Core FreeRTOS)

```
Core 0 (BLE Task)          Core 1 (Main Loop)
─────────────────          ──────────────────────────
BLE Scan & Connect    ←→   Mutex   →  Web Server
BLE Notify Receive         Shared      MQTT Publish
AES Decrypt                Data        Telegram Alert
Parse Voltage/SOC/Temp
```

---

## Telegram Alert Flow

```
BM6 อ่านค่า → Voltage < 11.8V หรือ SOC < 20%
         ↓
   เช็ค Cooldown (default 30 นาที)
         ↓
   POST api.telegram.org/bot<TOKEN>/sendMessage
         ↓
   ✅ ได้รับ notification บน Telegram
```

---

## การแก้ปัญหาเบื้องต้น

| ปัญหา | วิธีแก้ |
|-------|---------|
| BLE ไม่ connect | ตรวจ MAC Address ใน Config Portal |
| ค่าที่อ่านได้ผิด | อาจเป็น firmware version ต่างกัน ดู Serial Monitor dump hex |
| Telegram ไม่ส่ง | กด "ทดสอบส่ง Telegram" ใน portal ตรวจ Token/ChatID |
| Web portal ไม่เปิด | ดู IP จาก Serial Monitor |
| AP Mode ไม่ขึ้น | กด Reset บน ESP32 ค้างไว้ หรือ Factory Reset |

---

## License

MIT — ใช้ได้เลย ดัดแปลงได้ตามต้องการ
