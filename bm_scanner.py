import asyncio
from bleak import BleakScanner, BleakClient
from Crypto.Cipher import AES

from env_config import require_env

# AES Key for ANCEL BM6 / BM200
BM6_KEY = bytes([108, 101, 97, 103, 101, 110, 100, 255, 254, 48, 49, 48, 48, 48, 48, 57])
BM6_IV = bytes(16)  # 16 null bytes

# Handshake command byte sequence
BM6_HANDSHAKE = bytes.fromhex("697ea0b5d54cf024e794772355554114")

# Known UUIDs
WRITE_UUID = "0000fff3-0000-1000-8000-00805f9b34fb"
NOTIFY_UUID = "0000fff4-0000-1000-8000-00805f9b34fb"

TARGET_MAC = require_env("BM6_MAC")

def decrypt_bm6(data: bytes) -> bytes:
    if len(data) < 16:
        return b""
    cipher = AES.new(BM6_KEY, AES.MODE_CBC, BM6_IV)
    return cipher.decrypt(data[:16])

def parse_battery_packet(decrypted: bytes):
    if len(decrypted) < 9 or decrypted[0] != 0xd1 or decrypted[1] != 0x55 or decrypted[2] != 0x07:
        return None

    # Exact byte structure verified from live sensor:
    # Byte 4: Temperature (°C)
    # Byte 6: SOC (%)
    # Byte 7-8: Voltage (uint16 big-endian / 100.0 V)
    temp = decrypted[4]
    soc = decrypted[6]
    raw_volt = (decrypted[7] << 8) | decrypted[8]
    voltage = raw_volt / 100.0
    charging = bool(decrypted[5] & 0x01)

    return {
        "voltage": voltage,
        "temperature": temp,
        "soc": soc,
        "charging": charging
    }

def notification_handler(sender, data: bytes):
    print(f"\n📩 [RAW BLE Data Received] ({len(data)} bytes): {data.hex()}")
    decrypted = decrypt_bm6(data)
    print(f"🔓 [Decrypted Packet]: {decrypted.hex()}")

    parsed = parse_battery_packet(decrypted)
    if parsed:
        print("\n" + "═"*45)
        print(f"🔋 [BM6/BM200 Battery Sensor Status]")
        print(f"⚡ Voltage     : {parsed['voltage']:.2f} V")
        print(f"🌡 Temperature : {parsed['temperature']} °C")
        print(f"📊 SOC         : {parsed['soc']} %")
        print(f"🔌 Status      : {'Charging 🔌' if parsed['charging'] else 'Discharging 🔴'}")
        print("═"*45 + "\n")
    else:
        print("⚠️ Not a battery status packet or unknown format.")

async def scan_devices():
    print("🔍 [1/3] Scanning for BLE devices (5 seconds)...")
    devices = await BleakScanner.discover(timeout=5.0, return_adv=True)

    bm_device = None
    print("\n📡 Found BLE Devices:")
    for d, adv in devices.values():
        name = d.name or adv.local_name or "Unknown"
        address = d.address
        rssi = adv.rssi
        print(f"  • [{address}] {name} (RSSI: {rssi} dBm)")

        if address.upper() == TARGET_MAC.upper() or "BM6" in name.upper() or "BM200" in name.upper():
            bm_device = d

    return bm_device

async def connect_and_read(device):
    print(f"\n🔗 [2/3] Connecting to {device.name or 'BM6'} ({device.address})...")
    async with BleakClient(device.address) as client:
        if client.is_connected:
            print("✅ Connected successfully!")

            print(f"🔔 [3/3] Subscribing to notification characteristic ({NOTIFY_UUID})...")
            await client.start_notify(NOTIFY_UUID, notification_handler)

            print(f"✉️ Sending Handshake command to ({WRITE_UUID})...")
            await client.write_gatt_char(WRITE_UUID, BM6_HANDSHAKE, response=True)
            print("✨ Handshake sent! Waiting for battery data stream (15 seconds)...\n")

            await asyncio.sleep(15)
            await client.stop_notify(NOTIFY_UUID)
            print("👋 Finished reading session.")
        else:
            print("❌ Failed to connect to device.")

async def main():
    print("==================================================")
    print("  🔋 Python BM6 / ANCEL BM200 BLE Scanner Tool")
    print("==================================================")

    device = await scan_devices()

    if device:
        print(f"\n🎯 Target BM6 device detected: [{device.address}] {device.name}")
        try:
            await connect_and_read(device)
        except Exception as e:
            print(f"\n❌ Error during connection: {e}")
    else:
        print(f"\n⚠️ Target MAC '{TARGET_MAC}' or BM6/BM200 device not found in range.")
        print("💡 Make sure the BM6 monitor is connected to a battery and powered on.")

if __name__ == "__main__":
    asyncio.run(main())
