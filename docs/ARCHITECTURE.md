# Software architecture

`ControlCore.h` owns all controller states and timing. It has no GPIO, Wi-Fi, storage or wall-clock dependency. Both adapters feed it a monotonic millisecond time and apply its commands. The ESP32 adapter alone can write physical GPIO, and only when the compile-time hardware switch is enabled and its complete pin map is valid.

```mermaid
flowchart TD
  UI["Dashboard HTML / JS"] -->|HTTP API| FW["ESP32 adapter"]
  UI -->|Local HTTP API| SIM["Desktop adapter"]
  FW --> CORE["Shared ControlCore"]
  SIM --> CORE
  TEST["Native tests"] --> CORE
  FW --> NVS["Persistent timers"]
  FW -->|Hardware mode only| GPIO["GPIO drivers"]
```

## State transitions

```mermaid
stateDiagram-v2
  [*] --> Idle
  Idle --> Automatic: armed + start
  Idle --> Manual: armed + manual
  Automatic --> Idle: complete or disarm
  Manual --> Idle: complete or disarm
  Idle --> Stopped: stop or armed lease expired
  Automatic --> Stopped: stop or lease expired
  Manual --> Stopped: stop or lease expired
  Stopped --> Idle: reset, still disarmed
```

Armed permission is a separate flag. Boot, stop, disarm and stop reset leave outputs off. Automatic mode activates the first enabled channel, commands it off at its configured duration, waits 750 ms, then activates the next enabled channel. Only one channel can be commanded on at a time. A long scheduling delay never skips forward through multiple stages in one call.

Time intervals use unsigned 32-bit subtraction so short deadlines remain valid across `millis()` wraparound. The runtime counters use 64-bit accumulated command time. A complete missed 32-bit counter period is outside the intended scheduling model. Timing is software-based: WebServer operations and a stalled processor can delay a tick. The maximum observed loop gap is exposed for bench diagnostics, not as proof of a hard real-time deadline.

## Data ownership

| Data | Location | Restart behavior |
|---|---|---|
| Four duration values + schema | One NVS blob | Restored only after length/schema/range validation |
| GPIOs / hardware switch / active polarity | `BoardConfig.h` | Compile-time configuration |
| Armed/running/stopped state | RAM | Starts idle and disarmed |
| Commanded runtime / completed cycles | RAM | Reset |
| Last 48 events | RAM ring buffer | Reset |
| Wi-Fi password / control key | RAM | Regenerated and printed to Serial |
| Browser control key | Session storage when available | May remain until tab closes; invalid after controller reboot |

## Access and heartbeat

GET status/events are read-only and available to devices already on the local network. All mutation endpoints require `X-Aqua-Key`. There are no CORS allow headers; cross-origin pages cannot ordinarily send that custom header. This is a local prototype interface using HTTP, not end-to-end encryption.

The dashboard posts heartbeat while open and authorized. The core expires the six-second lease before accepting a late heartbeat. Expiry enters the latched stopped state; subsequent heartbeat does not restart outputs. The lease is shared by all clients with the key, so any authorized dashboard may keep it alive. One active operator is recommended.

## Extending the controller

A fourth channel can be configured with an unused suitable GPIO. The API and UI enumerate enabled channels. Software currently supports up to four channels but the default deployment contains three. An additional physical pump needs its own properly rated switching channel.

Sensor integration is future work. It must define the actual sensor model, electrical interface, units, calibration, disconnected/stale behavior and resulting control decisions. A placeholder reading is not a sensor driver. The current API returns `null` for absent sensors and does not implement automatic tank-level or water-quality decisions.
