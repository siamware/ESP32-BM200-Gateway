# ESP32-BM200 Gateway for LilyGO T-Display-S3

รุ่นนี้ใช้แกน BLE, Wi-Fi, Web Portal, MQTT และ Telegram เดียวกับโฟลเดอร์หลัก แต่เพิ่ม Dashboard บนจอ LCD ของ **LilyGO T-Display-S3 (ESP32-S3, ST7789 170x320)**

![BM200 T-Display-S3 background](assets/bm200_dashboard_bg_320x170.png)

## ภาพทดสอบจากบอร์ดจริง

![LilyGO T-Display-S3 แสดงข้อมูล BM200 ผ่าน BLE](../docs/images/t-display-s3-bm200-live-dashboard.jpg)

ทดสอบกับ BM200 จริงแล้ว: แรงดัน `13.04 V`, SOC `100%`, อุณหภูมิ `25°C`, สถานะ `LOAD` และตัวบ่งชี้ Wi-Fi/BLE เป็นสีเขียว

## หน้าจอและปุ่ม

- Dashboard แบบ landscape 320x170 แสดง Voltage, SOC, Temperature และ Charging state
- ปุ่มซ้าย (GPIO0): สลับระหว่าง Dashboard และหน้าแสดง IP ของ Web Portal
- ปุ่มขวา (GPIO14): กดค้าง 2 วินาทีเพื่อ Restart อุปกรณ์
- เมื่อยังไม่ได้ตั้งค่า Wi-Fi จอแสดง `SETUP MODE` และเปิด AP `BM200-Setup` ที่ `http://192.168.4.1`

ภาพพื้นหลังถูกเก็บเป็น PNG และแปลงเป็น RGB565 C header ที่ใช้จาก flash โดยตรง จึงไม่ต้องใช้ SD card หรือ LittleFS

## เตรียมค่าเฉพาะเครื่อง

ใช้ `.env` และ `secrets.h` ชุดเดียวกับโปรเจกต์หลัก:

```powershell
python .\generate_secrets.py
```

## Libraries

- PubSubClient 2.8+
- ArduinoJson 7.x
- [GFX Library for Arduino](https://github.com/moononournation/Arduino_GFX) 1.6.7+

หากเปลี่ยนไฟล์ `assets/bm200_dashboard_bg_320x170.png` ให้สร้าง C header ใหม่ก่อน compile:

```powershell
.\T-Display-S3\tools\generate_rgb565_background.ps1
```

## Arduino IDE settings

```
Board                 : ESP32S3 Dev Module
USB CDC On Boot       : Enabled
Flash Size            : 16MB (128Mb)
Partition Scheme      : 16M Flash (3MB APP/9.9MB FATFS)
PSRAM                 : OPI PSRAM
Upload Mode           : UART0 / Hardware CDC
```

เปิด `T-Display-S3.ino` แล้ว Compile/Upload ได้เลย โดยไม่ได้ใช้ framebuffer จึงใช้ PSRAM เพียงเป็นทรัพยากรสำรองของระบบเท่านั้น

> หมายเหตุ: อย่ากดปุ่มซ้ายค้างไว้ขณะเสียบ USB เพราะ GPIO0 เป็นขา Boot ของ ESP32-S3
