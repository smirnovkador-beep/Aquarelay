#!/usr/bin/env python3
"""Integration checks against a running localhost simulator; never point at hardware."""
import json
import time
from urllib.error import HTTPError
from urllib.parse import urlencode
from urllib.request import Request, urlopen

BASE = "http://127.0.0.1:8080"


def request(path, data=None, authenticated=True):
    headers = {"X-Aqua-Key": "preview-only"} if authenticated else {}
    body = None if data is None else urlencode(data).encode()
    try:
        with urlopen(Request(BASE + path, body, headers), timeout=3) as response:
            return response.status, json.load(response)
    except HTTPError as error:
        return error.code, json.load(error)


def main():
    _, state = request("/api/status")
    assert state["hardware_enabled"] is False and state["version"].endswith("-desktop")
    request("/api/stop", {})
    request("/api/reset", {})
    assert request("/api/arm", {}, authenticated=False)[0] == 401
    assert request("/api/start", {})[0] == 409
    assert request("/api/settings", {"ms0": 100})[0] == 400
    assert request("/api/settings", {f"ms{i}": 100 for i in range(4)})[0] == 200
    assert request("/api/arm", {})[0] == 200
    assert request("/api/settings", {f"ms{i}": 100 for i in range(4)})[0] == 409
    assert request("/api/manual", {"channel": "0junk", "duration_ms": 100})[0] == 400
    assert request("/api/manual", {"channel": 3, "duration_ms": 100})[0] == 409
    before = request("/api/status")[1]["completed_cycles"]
    assert request("/api/start", {})[0] == 200
    deadline = time.monotonic() + 4
    observed = set()
    while time.monotonic() < deadline:
        state = request("/api/status")[1]
        assert sum(c["command_on"] for c in state["channels"]) <= 1
        observed.add(state["active_channel"])
        request("/api/heartbeat", {})
        if state["mode"] == "idle":
            break
        time.sleep(0.03)
    assert state["completed_cycles"] == before + 1
    assert {0, 1, 2}.issubset(observed)
    assert request("/api/manual", {"channel": 0, "duration_ms": 30000})[0] == 200
    time.sleep(6.2)
    # A late heartbeat itself must not rescue an expired lease.
    request("/api/heartbeat", {})
    state = request("/api/status")[1]
    assert state["mode"] == "stopped" and not state["armed"]
    assert not any(c["command_on"] for c in state["channels"])
    assert request("/api/start", {})[0] == 409
    events = request("/api/events")[1]["events"]
    assert any(e["event"] == "heartbeat_lost" for e in events)
    request("/api/reset", {})
    request("/api/settings", {f"ms{i}": 3000 for i in range(4)})
    print("API integration: auth, validation, sequencing, single-output invariant, lease expiry and latch passed")


if __name__ == "__main__":
    main()
