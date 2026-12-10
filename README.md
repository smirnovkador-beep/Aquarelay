# AquaRelay

**An ESP32 controller for a three-pump water-reclamation prototype.**

AquaRelay explores an affordable retrofit water-reclamation system for car washes: collect used wash water, separate free oil and sediment, filter it, store it and reuse it for suitable washing stages. This repository contains the prototype controller, a local web dashboard, a desktop simulator and engineering documentation.

> **Release candidate — not yet validated on the physical prototype.** Basic pump switching with earlier code has been reported working by the project owner. This new firmware requires board compilation and a bench acceptance test. Its default configuration is **SIMULATION**, which does not initialize or write any pump GPIO.

![Dashboard in explicitly labelled desktop simulation](docs/dashboard-preview.png)

## Implemented software

| Capability | Implementation |
|---|---|
| Phone/tablet control | ESP32 access point and responsive dashboard; no internet or CDN required |
| Three configured pump channels | Proposed GPIO23, GPIO25, GPIO26; optional fourth channel disabled |
| Automatic cycle | P1 → pause → P2 → pause → P3; no blocking stage delays |
| Manual operation | One selected channel, bounded duration, no simultaneous pump commands |
| Editable timers | 0.1–30 seconds per channel, saved in ESP32 NVS |
| Start permission | Arm explicitly after boot; never resume automatically after restart |
| Stop latch | Stop clears outputs and permission; reset and re-arm before another run |
| Heartbeat supervision | A 6-second software lease, refreshed by the authorized dashboard |
| Diagnostics | Uptime, free heap, maximum main-loop gap, commanded runtime per channel |
| Event log | Last 48 events in RAM, browser CSV export |
| Local operator access | Generated Wi-Fi password and generated control key, printed over Serial |
| Desktop simulator | The same C++ state machine behind a localhost HTTP server |
| Automated checks | Native control tests, frontend checks, and a GitHub Actions ESP32 build job |

The dashboard reports **commands**, not measured motor motion or water flow. No flow, level, temperature or water-quality sensor has been confirmed or integrated. It does not report invented water savings, purification percentages or energy consumption. Water-treatment effectiveness needs physical sampling and testing.

## Start here

- **Arduino IDE and phone:** [Russian quick start](docs/QUICKSTART_RU.md).
- **Connections and provisional GPIO map:** [hardware notes](docs/HARDWARE.md).
- **Design and control states:** [architecture](docs/ARCHITECTURE.md).
- **Endpoints and parameters:** [API reference](docs/API.md).
- **Checks completed / physical checks still required:** [validation](docs/VALIDATION.md).
- **Uploading the repository:** [GitHub instructions](docs/GITHUB_RU.md).

## Desktop demonstration

Requirements: Python 3.9+ and a C++17 `g++` compiler. On Windows, WSL is one possible environment. No third-party Python packages are required.

```sh
python3 tools/simulate.py
```

Open `http://127.0.0.1:8080`, enter the **desktop-only** key `preview-only`, connect, arm and start. The simulator binds only to localhost. It cannot operate an ESP32 or a physical pump. Settings are kept in `.build/simulator-settings.json`; counters and logs reset on restart.

## ESP32 firmware

Open `firmware/AquaRelay/AquaRelay.ino` in Arduino IDE with **esp32 by Espressif Systems** installed. Select the board matching the actual ESP32 and its port. The proposed GPIO map is for the original ESP32/WROOM family, not ESP32-C3/S2/S3.

All sketch headers, including the generated dashboard, are already present. Keep `board::kHardwareEnabled = false` for the first upload. Serial Monitor at **115200 baud** prints the network name, generated network password, dashboard address and separate control key. These credentials change at each reboot and are not committed to this repository.

Before switching `kHardwareEnabled` to `true`, verify the actual pins, module trigger polarity, pump supply ratings and water-path sequence. Follow [the bench checklist](docs/VALIDATION.md). Do not simply enable hardware mode on unknown existing wiring.

## Development

```sh
python3 tools/embed_web.py
python3 tools/check.py
```

The editable dashboard is `web/index.html`; `WebAssets.h` is generated from it. `ControlCore.h` has no Arduino dependency. The desktop simulator and firmware reuse that core rather than implementing independent pump sequences.

Repository layout:

| Path | Purpose |
|---|---|
| `firmware/AquaRelay/` | Arduino sketch, board configuration, controller core, embedded UI |
| `web/index.html` | Dashboard source |
| `tools/` | Simulator, asset generation, local checks |
| `tests/` | State-machine and browser checks |
| `docs/` | Setup, API, architecture, wiring, validation |
| `.github/workflows/ci.yml` | Automated build and checks after upload |

## Scope and limitations

This is a timed exhibition controller, not a sensor-controlled treatment plant. The physical hydraulic layout may require a different sequence. It has no dry-run, overflow, blocked-filter or overcurrent detection. Software stop and lease handling require a responsive processor/main loop and do not replace physical power isolation. Outputs can float before firmware starts; appropriate electrical biasing and independent power switching must be checked on the actual modules.

Diagnostics do not prove that a pump or filter works. Runtime is accumulated **commanded ON time**. No state or cycle counter survives reboot except the configured timing values. The local HTTP control key is an additional access gate, not encrypted transport or industrial security.

## Primary technical references

- [Espressif Arduino-ESP32 Wi-Fi API](https://docs.espressif.com/projects/arduino-esp32/en/latest/libraries/wifi.html)
- [Espressif Preferences / NVS API](https://docs.espressif.com/projects/arduino-esp32/en/latest/libraries/preferences.html)
- [Espressif WebServer implementation](https://github.com/espressif/arduino-esp32/tree/master/libraries/WebServer)

These references describe the platform APIs. They are not evidence that this particular prototype has passed hardware validation.
