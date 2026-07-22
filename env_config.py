"""Small dependency-free .env reader for the local project tools."""

from pathlib import Path


PROJECT_ROOT = Path(__file__).resolve().parent
ENV_PATH = PROJECT_ROOT / ".env"


def load_env(path: Path = ENV_PATH) -> dict[str, str]:
    values: dict[str, str] = {}
    if not path.exists():
        return values

    for raw_line in path.read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        key, value = line.split("=", 1)
        value = value.strip()
        if len(value) >= 2 and value[0] == value[-1] and value[0] in "\"'":
            value = value[1:-1]
        values[key.strip()] = value
    return values


ENV = load_env()


def require_env(key: str) -> str:
    value = ENV.get(key, "")
    if not value:
        raise RuntimeError(
            f"Missing {key} in {ENV_PATH}. Copy .env.example to .env and fill it in."
        )
    return value
