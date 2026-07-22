"""Generate the ignored Arduino secrets.h file from the local .env file."""

from pathlib import Path

from env_config import ENV, ENV_PATH


OUTPUT_PATH = Path(__file__).resolve().parent / "ESP32_BM200_Gateway" / "secrets.h"

STRING_KEYS = {
    "WIFI_SSID": "LOCAL_WIFI_SSID",
    "WIFI_PASSWORD": "LOCAL_WIFI_PASS",
    "BM6_MAC": "LOCAL_BM6_MAC",
    "MQTT_BROKER": "LOCAL_MQTT_BROKER",
    "MQTT_TOPIC": "LOCAL_MQTT_TOPIC",
    "TELEGRAM_BOT_TOKEN": "LOCAL_TELEGRAM_BOT_TOKEN",
    "TELEGRAM_CHAT_ID": "LOCAL_TELEGRAM_CHAT_ID",
}

VALUE_KEYS = {
    "MQTT_ENABLED": ("LOCAL_MQTT_ENABLED", "false"),
    "MQTT_PORT": ("LOCAL_MQTT_PORT", "1883"),
    "TELEGRAM_ENABLED": ("LOCAL_TELEGRAM_ENABLED", "false"),
    "VOLT_LOW_THRESHOLD": ("LOCAL_VOLT_LOW_THRESHOLD", "11.8f"),
    "SOC_LOW_THRESHOLD": ("LOCAL_SOC_LOW_THRESHOLD", "20"),
    "ALERT_COOLDOWN_MIN": ("LOCAL_ALERT_COOLDOWN_MIN", "30"),
    "BLE_READ_INTERVAL_SEC": ("LOCAL_BLE_READ_INTERVAL_SEC", "60"),
}


def c_string(value: str) -> str:
    return value.replace("\\", "\\\\").replace('"', '\\"')


def normalize_value(key: str, value: str) -> str:
    if key.endswith("_ENABLED"):
        return "true" if value.lower() in {"1", "true", "yes", "on"} else "false"
    if key == "VOLT_LOW_THRESHOLD" and not value.lower().endswith("f"):
        return f"{value}f"
    return value


def main() -> None:
    if not ENV_PATH.exists():
        raise SystemExit(f"Missing {ENV_PATH}; copy .env.example to .env first.")

    lines = [
        "#pragma once",
        "// Generated from .env by generate_secrets.py. Do not commit this file.",
        "",
    ]
    for env_key, macro in STRING_KEYS.items():
        lines.append(f'#define {macro} "{c_string(ENV.get(env_key, ""))}"')
    for env_key, (macro, default) in VALUE_KEYS.items():
        value = normalize_value(env_key, ENV.get(env_key, default))
        lines.append(f"#define {macro} {value}")

    OUTPUT_PATH.write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print(f"Generated {OUTPUT_PATH}")


if __name__ == "__main__":
    main()
