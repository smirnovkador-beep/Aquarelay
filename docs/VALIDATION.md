# Validation record

Release: `0.1.0-rc1` · Prepared: **10 December 2026**.

## Checks completed in the development environment

| Check | Result and scope |
|---|---|
| Portable C++ controller | **PASS** — compiled with g++ C++17, warnings treated as errors |
| Ten state-machine scenarios | **PASS** — boot permission, stages, gaps, stop/reset, disabled channels, invalid durations, lease timeout, wraparound, command runtime, bounded event ring |
| Embedded dashboard consistency | **PASS** — generated header matches `web/index.html` |
| JavaScript syntax | **PASS** — Node.js syntax check |
| Python tool syntax | **PASS** — parsed by Python |
| Local HTTP API integration | **PASS** — unauthenticated mutation rejected, malformed parameters rejected, three-stage sequence, only one output at a time, expired lease, stop latch |
| Browser workflow in desktop simulator | **PASS** — operator access, automatic start, active-channel display, stop and reset |
| Mobile layout | **PASS** — checked at 390 × 844 CSS pixels, no horizontal overflow; desktop checked at 1440 px width |
| Browser runtime errors during tested workflow | None observed in Chromium |
| Full ESP32 target compilation | **NOT COMPLETED locally** — Arduino CLI could not fetch its indexes through its network path. A GitHub Actions build targeting `esp32:esp32:esp32` with core `3.3.0` is included but has not been run in the user's repository |
| Physical ESP32 / pump verification of this release | **NOT PERFORMED** |
| Water-treatment performance | **NOT MEASURED** |

`docs/dashboard-preview.png` is a screenshot of the desktop **simulation**, not evidence of a running physical water-reclamation installation. The simulator and ESP32 share the control core, but the simulator does not exercise Wi-Fi firmware, real GPIO, NVS or electrical behavior.

## Reproduce the checks

```sh
python3 tools/check.py
```

In one terminal:

```sh
python3 tools/simulate.py
```

In a second terminal:

```sh
python3 tests/api_test.py
```

Optional browser checks require the Python `playwright` package and an installed Playwright Chromium. With the simulator still running:

```sh
python3 tests/browser_test.py
```

API/browser checks operate on the localhost simulator and modify its settings/state. They are not hardware acceptance tests. The browser check writes a current simulation screenshot to the documentation.

## Bench acceptance — fill in actual results

Before enabling outputs, verify pump ratings, power supply, driver count, trigger polarity, common reference and actual GPIO mapping. Keep a physical means of removing pump power accessible.

| Test | Expected behavior | Actual result |
|---|---|---|
| Compile in Arduino IDE / CI | Correct target compiles without errors | Pending |
| Upload with hardware disabled | UI runs, simulation banner visible, no pump GPIO writes | Pending |
| Power/reset with properly biased driver inputs | No unintended pump operation | Pending |
| P1 manual, short interval | Only physical pump P1 runs and stops | Pending |
| P2 manual, short interval | Only physical pump P2 runs and stops | Pending |
| P3 manual, short interval | Only physical pump P3 runs and stops | Pending |
| Full configured sequence | P1, pause, P2, pause, P3; no overlap | Pending |
| Stop while each pump is on | Outputs commanded off; restart blocked until reset and arm | Pending |
| Disconnect all authorized panels | Software stop after lease expiry; measure observed stop delay | Pending |
| Stop reset | No immediate pump restart | Pending |
| Reboot during a run | Starts idle and disarmed; check physical reset behavior | Pending |
| Change timers and reboot | Durations persist; running state does not | Pending |
| Supply under starting load | Stable ESP32, suitable current capacity, no overheating | Pending |
| Actual water-path sequence | No dry-running, unwanted backflow, leaks or overflow in the tested setup | Pending |

Record board model, installed Arduino core version, pump models/ratings, driver markings, supply ratings, GPIOs, date and observations. Do not change a pending result to passed based solely on the computer simulation.
