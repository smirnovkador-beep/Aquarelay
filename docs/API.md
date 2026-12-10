# Local HTTP API

Base: the HTTP address printed by the ESP32, normally `http://192.168.4.1`. Desktop preview uses `http://127.0.0.1:8080`.

All responses are JSON except `/`, which serves HTML. Mutation endpoints require header `X-Aqua-Key: <current Serial control key>`. Parameters are `application/x-www-form-urlencoded`. Neither control credentials nor network passwords should be published.

| Method | Path | Parameters / behavior |
|---|---|---|
| GET | `/` | Dashboard |
| GET | `/api/status` | Mode, permission, virtual/physical mode, channels, timings and diagnostics |
| GET | `/api/events` | `events` array, oldest first, maximum 48 |
| POST | `/api/heartbeat` | Refresh operator lease after checking expiry |
| POST | `/api/arm` | Allow starting; idle only, valid pin map required |
| POST | `/api/disarm` | Stop active command and clear permission; does not clear a stop latch |
| POST | `/api/start` | Start first enabled channel; armed and idle only |
| POST | `/api/manual` | `channel=0..3`, `duration_ms=100..30000`; enabled channel, armed and idle only |
| POST | `/api/stop` | All command outputs off; latch stopped and disarm |
| POST | `/api/reset` | Stopped → idle, still disarmed |
| POST | `/api/settings` | All four fields `ms0`…`ms3`, each `100..30000`; disarmed and not running only |

Response codes: 200 success, 400 malformed/out-of-range parameters, 401 invalid key, 404 unknown route, 409 state conflict, 503 storage failure. Example command result: `{"ok":true}`. Some errors contain `error` without an `ok` field; clients should check HTTP status.

Channel IDs are zero based; P1 is channel 0. GPIOs are only assignable in the firmware configuration, not remotely. Disabled channels remain in status with `enabled:false`. `command_on:true` is a software command and does not confirm motor rotation. `runtime_ms` means commanded ON duration, and `completed_cycles` counts complete automatic sequences since boot.

Event fields: `sequence`, `at_ms` (time since boot), `event` (stable name), `channel` (`-1` when not channel-specific). Sequence and time counters can wrap. Clients should display the returned bounded snapshot rather than assuming an unlimited event history.

The desktop simulator exposes the same routes but is always virtual. It stores timings locally rather than in NVS and returns `null` for ESP32-only diagnostics. Its public `preview-only` key has no relationship to device credentials.
