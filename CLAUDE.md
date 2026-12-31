# CLAUDE.md — porting this firmware to other Xteink devices

This repo is a **Xteink X3** customization of CrossLink 2.0 (source snapshot `platformio.ini` version `20260424`, from `https://gitee.com/daixinchun/xteink`). `main` is the current X3 build.

If you are asked to port it to another Xteink device (X4, X4 Pro/Classic, etc.), read this first.

## What is custom vs upstream

Custom commits since upstream `master` (`5a93c1b`) live on top of:

- `feat/english-ui` — English UI: `src/I18n.h` (X-macro table + `L3` helper), `src/SettingsLists.h`, `src/CrossPointSettings.*`, and localized activities; `scripts/check_i18n.py`.
- `feat/crosslink-ui` — themes: `ThemeType` in `src/components/UITheme.h` (`Lyra`, `Fengyan`, `CrossLinkV2`, `CrossLinkPixel`, `CyberSigil`, `Y2K`), implementation in `src/components/themes/crosslink/` (`CrossLinkTheme.cpp/.h`, `Icons.h`, `Artwork.h`, `SigilArt.h`, `Y2K.h`), `src/activities/home/HomeActivity.cpp`, `src/activities/settings/SettingsActivity.cpp`.
- `fix/x3-time-weather` — time sync and weather:
  - `src/ReaderClock.h/.cpp`
  - `src/main.cpp`
  - `lib/hal/DS3231RTC.cpp`
  - `src/activities/network/WifiSelectionActivity.cpp`
  - `src/network/CrossPointWebServerActivity.cpp`
  - `src/activities/reader/KOReaderSyncActivity.cpp`
  - `scripts/dashboard_weather.py`
- Y2K/footer tweaks and Fahrenheit in later commits on `main`.

Do not rewrite/drop these; port them.

## Target device differences to handle

### 1. Display geometry (the main UI porting job)

The new themes are laid out for the X3's **528×792** portrait display. Other devices differ (e.g. X4 is **480×800**). There are hard-coded pixel coordinates in:

- `src/components/themes/crosslink/CrossLinkTheme.cpp` (2.0 dashboard card, tabs, settings rows, Y2K panels, mascot stamp, footer)
- `src/components/themes/crosslink/Y2K.h`, `SigilArt.h`, `Artwork.h` (art bitmaps)
- `src/activities/home/HomeActivity.cpp` (CrossLink menu / tab geometry, cover sizes)
- `src/components/themes/fengyan/FengyanTheme.cpp` / `lyra/LyraTheme.cpp` are upstream and may already have their own metrics — reuse their pattern.

Approach: introduce per-device metrics/scaling (or `ThemeMetrics` values per target) instead of 528/792 literals; verify no text/glyph runs off-screen, no button-hint overflow, and tabs still line up. Host rendering tests/harnesses from `feat/crosslink-ui` are useful; run them for the target dimensions and inspect.

Keep all **six** themes selectable and preserve stored `uiTheme` values 0..5 (`Fengyan, Lyra, CrossLinkV2, CrossLinkPixel, CyberSigil, Y2K`).

### 2. Hardware flag and SDKs

- `platformio.ini` already defines `x3_base` (`-DCROSSPOINT_X3=1`, `open-x3-sdk`) and `x4_base` (`open-x4-sdk`), plus envs:
  - X3: `x3_default`, `x3_gh_release`, `x3_slim`
  - X4: `default`, `gh_release`, `gh_release_rc`, `slim` (and `native` for host tests)
- `CROSSPOINT_X3` gates X3-only hardware: I2C fuel gauge, DS3231 RTC, QMI8658 IMU/tilt/tap, `HalPowerManager` I2C init.
- For X4: no DS3231 RTC. Verify `syncNtpTime()`/`ReaderClock` path still works without RTC (`DS3231RTC` calls must stay guarded or stubbed); WiFi-set system clock is the only time source across reboots unless target adds RTC.
- For X4 Pro/Classic (ESP32-S3) this old source may lack board support; check `platformio.ini`, `open-*-sdk`, display/input managers before promising support.

### 3. Time sync

Current X3 flow:
- Boot applies Central Time (`CST6CDT,M3.2.0,M11.1.0`), reads RTC via `DS3231RTC::syncSystemFromRTC()`, and if `autoSyncTimeOnBoot` is enabled schedules WiFi/NTP; a successful NTP callback triggers `DS3231RTC::syncRTCFromSystem()`.
- Manual WiFi (`WifiSelectionActivity`) and KOReader sync use the same NTP servers/timezone and persist to RTC.
- For non-X3 targets: date/time displaying and NTP should still work, but RTC persistence only exists on X3. Timezone is hardcoded to San Antonio/Central in `ReaderClock`; make it a setting or parameter if generalizing.

### 4. Weather/dashboard

`HomeActivity::loadDashboard()` reads `/dashboard.json` from SD root regardless of device; `scripts/dashboard_weather.py` is target-independent. `dashboard.json` values are Fahrenheit now (script requests `temperature_unit=fahrenheit`). Date must match the device's local date.

### 5. Storage / partitions / flashing

- `partitions.csv` currently defines the CrossLink layout (`app0` 0x10000/0x800000, `app1` 0x810000/0x60000, spiffs 0x870000/0x780000). Flashing app-only is only safe if the device already has this layout; otherwise use the matching full-flash/partition procedure for that device and keep a full stock backup.
- Firmware is tight: latest X3 build is ~8.34 MB with ~45 KB spare in app0. Adding target support or fonts can exceed it; watch flash size and prefer shared code.

### 6. Build/test checks before handing back

```fish
pio run -e x3_gh_release        # X3 release
pio run -e gh_release           # X4 release (if porting to X4)
python3 scripts/check_i18n.py
pio test -e native
git diff --check
```

Report exact binary sizes/free space, hashes if useful, what was verified on hardware vs only compiled/host-rendered, and never flash a device without being asked. Keep `LICENSE` and upstream attribution intact; keep README/CLAUDE.md updated if device support changes.
