"""Update dashboard.json in the current directory with Open-Meteo temperatures in Fahrenheit.

Run with latitude and longitude, then copy dashboard.json to the SD root.
Optional keys preserved in the file include minutes (1–1440) and tasks (up to five strings).
Weather data by Open-Meteo https://open-meteo.com/ under CC BY 4.0.
"""
import argparse
import json
from datetime import datetime
from zoneinfo import ZoneInfo
from pathlib import Path
from urllib.parse import urlencode
from urllib.request import urlopen


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("latitude", type=float)
    parser.add_argument("longitude", type=float)
    parser.add_argument("--timezone", default="America/Chicago")
    args = parser.parse_args()
    path = Path("dashboard.json")
    data = json.loads(path.read_text(encoding="utf-8")) if path.exists() else {}
    query = urlencode(dict(latitude=args.latitude, longitude=args.longitude, timezone=args.timezone,
                           temperature_unit="fahrenheit",
                           current="temperature_2m", daily="temperature_2m_max,temperature_2m_min",
                           forecast_days=1))
    with urlopen("https://api.open-meteo.com/v1/forecast?" + query, timeout=15) as response:
        forecast = json.load(response)
    daily = forecast["daily"]
    today = datetime.now(ZoneInfo(args.timezone)).date().isoformat()
    if daily["time"][0] != today or forecast["current"]["time"][:10] != today:
        parser.error("forecast does not match today in " + args.timezone)
    data.update(date=int(daily["time"][0].replace("-", "")),
                temp=round(forecast["current"]["temperature_2m"]),
                low=round(daily["temperature_2m_min"][0]), high=round(daily["temperature_2m_max"][0]))
    content = json.dumps(data, ensure_ascii=False, indent=2) + "\n"
    if len(content.encode()) > 4096:
        parser.error("dashboard.json exceeds the 4096-byte limit")
    path.write_text(content, encoding="utf-8")
    print(path.resolve(), content.strip())


if __name__ == "__main__":
    main()
