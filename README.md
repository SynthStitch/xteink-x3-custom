# xteink-x3-custom

Custom CrossLink firmware for the **Xteink X3** e-reader (ESP32-C3, 528×792 e-ink), built from the public CrossLink 2.0 source (`gitee.com/daixinchun/xteink`, version 20260424) with English UI, extra themes, fixed time sync, and a weather/task dashboard.

Based on CrossLink by DaisonChun / the CrossLink community, itself a fork of CrossPoint Reader. MIT licensed — see `LICENSE`.

## Features

- **English UI** selectable alongside Simplified and Traditional Chinese; English is the default for fresh/reset settings.
- **Six selectable themes** (`Settings → Display → Theme`):
  - `Fengyan`, `Lyra` (original)
  - `CrossLink 2.0` — tabbed reading dashboard, four-tab layout
  - `CrossLink Pixel` — pixel-art monochrome UI
  - `Cyber Sigil` — cybersigilism / sigil styling
  - `Y2K` — wireframe globes, halftone, registration marks, mascot
- **Central Time (America/Chicago) NTP + DS3231 RTC sync** on X3:
  - `autoSyncTimeOnBoot` works on X3; synced time is written back to the RTC.
  - Manual WiFi and KOReader sync use the same NTP/timezone path.
  - DST rules for Central Time are handled via the POSIX TZ rule.
- **Dashboard** (`/dashboard.json` on SD root) with weather, daily reading goal, and up to five tasks. The Y2K/CrossLink dashboard reads it.
- **Weather helper** `scripts/dashboard_weather.py` generates `dashboard.json` for San Antonio (or any lat/lon) in Fahrenheit using Open-Meteo.
- **Web pages** (Home / Library / Settings) localized in English and Chinese.
- **Translation tooling** `scripts/check_i18n.py` and host rendering/smoke tests.

## Current status

Built and tested on **Xteink X3** only (`x3_gh_release`). Other devices are not yet verified — see `CLAUDE.md` for the porting guide.

- Branch `main` = `fix/x3-time-weather` (latest X3 build, including Y2K tweaks and weather fixes).
- Other branches kept for history:
  - `master` — upstream source snapshot
  - `feat/english-ui` — English language work
  - `feat/crosslink-ui` — CrossLink 2.0 / Pixel themes
  - `fix/x3-time-weather` — time sync, weather and Y2K tweaks

## Build

Requires PlatformIO (the environment used here has it at `~/.platformio`).

```fish
pio run -e x3_gh_release
```

Output: `.pio/build/x3_gh_release/firmware.bin`.

Check translations/smoke tests:

```fish
python3 scripts/check_i18n.py
pio test -e native
```

## Flashing (X3, app-only)

This build uses the **CrossLink partition layout** (`app0` at `0x10000`, size `0x800000` = 8,388,608 bytes). It does not fit the original stock X3 partition table (`app0` = `0x770000`). Verify the live partition table matches `partitions.csv` before flashing an app-only image, and keep a full stock backup if you ever want to return to stock.

```fish
# Confirm current layout first (read-only)
~/.platformio/penv/bin/python ~/.platformio/packages/tool-esptoolpy/esptool.py \
  --chip esp32c3 -p /dev/ttyACM0 read_flash 0x8000 0xC00 /tmp/live-parts.bin
cmp /tmp/live-parts.bin .pio/build/x3_gh_release/partitions.bin

# Flash boot selector + app (only if the partition table matches)
~/.platformio/penv/bin/python ~/.platformio/packages/tool-esptoolpy/esptool.py \
  --chip esp32c3 -p /dev/ttyACM0 write_flash \
  0xe000 ~/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin \
  0x10000 .pio/build/x3_gh_release/firmware.bin
```

After flashing, reboot the reader. Settings and books stay on the SD card. The stock backup is the user's full 16 MB flash dump — never overwrite it.

## Weather / dashboard

Generate `dashboard.json` in the current directory and copy it to the SD card root:

```fish
python3 scripts/dashboard_weather.py 29.4241 -98.4936 --timezone America/Chicago
cp dashboard.json /path/to/sdcard/
```

The file is read only if its `date` matches the reader's local date. Optional fields: `minutes` (daily reading goal, 1–1440) and `tasks` (up to five short strings). Existing `minutes`/`tasks` are preserved when regenerating weather.

## Thanks

- CrossPoint Reader (`crosspoint-reader/crosspoint-reader`)
- CrossLink (`DaisonChun/crosslink`, `daixinchun/xteink`)
- Open-Meteo for weather data (CC BY 4.0)
