import requests
import json

from env_config import require_env

# ── Telegram Configuration ─────────────────────────────────────
BOT_TOKEN = require_env("TELEGRAM_BOT_TOKEN")
CHAT_ID = require_env("TELEGRAM_CHAT_ID")

def send_telegram_alert(voltage: float, temp: int, soc: int, is_charging: bool, is_test: bool = False):
    """
    ส่งข้อความแจ้งเตือนสถานะแบตเตอรี่ BM6 / BM200 ไปยัง Telegram Bot
    """
    url = f"https://api.telegram.org/bot{BOT_TOKEN}/sendMessage"

    status_str = "🔌 กำลังชาร์จ (Charging)" if is_charging else "🔴 ใช้งานอยู่ (Discharging)"
    header = "🧪 *[TEST] ESP32-BM200 Battery Alert*" if is_test else "🔋 *BM200 Battery Alert Notification*"

    # Format message with Markdown
    message = (
        f"{header}\n\n"
        f"⚡ *Voltage*     : `{voltage:.2f} V`\n"
        f"🌡 *Temperature* : `{temp} °C`\n"
        f"📊 *SOC*         : `{soc} %`\n"
        f"🔴 *Status*      : {status_str}\n\n"
    )

    # Add Warning footer if conditions met
    if voltage < 11.8:
        message += "⚠️ *คำเตือน: แรงดันไฟแบตเตอรี่ต่ำกว่า 11.8 V!*\n"
    if soc < 20:
        message += "⚠️ *คำเตือน: ความจุแบตเตอรี่ (SOC) ต่ำกว่า 20%!*\n"
    if voltage >= 11.8 and soc >= 20:
        message += "✅ *สถานะแบตเตอรี่ปกติในระดับปลอดภัย*\n"

    payload = {
        "chat_id": CHAT_ID,
        "text": message,
        "parse_mode": "Markdown"
    }

    try:
        print(f"📡 Sending request to Telegram API (Chat ID: {CHAT_ID})...")
        response = requests.post(url, json=payload, timeout=10)
        res_json = response.json()

        if res_json.get("ok"):
            print("✅ [SUCCESS] Telegram message sent successfully!")
            print(f"💬 Message ID: {res_json['result']['message_id']}")
            return True
        else:
            print("❌ [ERROR] Failed to send message:")
            print(json.dumps(res_json, indent=2, ensure_ascii=False))
            return False

    except Exception as e:
        print(f"❌ [EXCEPTION] Network or API Error: {e}")
        return False

def main():
    print("==================================================")
    print("  ✈️ Python Telegram Bot Alert Test Tool")
    print("==================================================")
    print(f"Bot Token : {BOT_TOKEN[:15]}...")
    print(f"Chat ID   : {CHAT_ID}\n")

    # Test 1: Normal / Current battery state (13.09V, 28°C, 100% SOC)
    print("--- [Test 1: Normal Battery Status Notification] ---")
    send_telegram_alert(voltage=13.09, temp=28, soc=100, is_charging=False, is_test=True)

    print("\n" + "-"*50 + "\n")

    # Test 2: Low battery warning state (11.50V, 29°C, 15% SOC)
    print("--- [Test 2: Low Battery Alert Warning Notification] ---")
    send_telegram_alert(voltage=11.50, temp=29, soc=15, is_charging=False, is_test=True)

if __name__ == "__main__":
    main()
