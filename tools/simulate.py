#!/usr/bin/env python3
"""Run the shared C++ controller and dashboard locally. Requires Python 3 and g++."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlsplit
import argparse
import json
import shutil
import subprocess
import threading

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / ".build"
KEY = "preview-only"
LOCK = threading.Lock()
SETTINGS = BUILD / "simulator-settings.json"
worker = None


def exchange(command):
    with LOCK:
        worker.stdin.write(command + "\n")
        worker.stdin.flush()
        reply = worker.stdout.readline()
        if not reply:
            raise RuntimeError("Simulator worker stopped")
        return json.loads(reply)


class Handler(BaseHTTPRequestHandler):
    def log_message(self, *_):
        pass

    def reply(self, code, body, mime="application/json; charset=utf-8"):
        if not isinstance(body, bytes):
            body = json.dumps(body).encode()
        self.send_response(code)
        self.send_header("Content-Type", mime)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.send_header("X-Content-Type-Options", "nosniff")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        path = urlsplit(self.path).path
        if path == "/":
            self.reply(200, (ROOT / "web/index.html").read_bytes(), "text/html; charset=utf-8")
        elif path in ("/api/status", "/api/events"):
            self.reply(200, exchange(path.rsplit("/", 1)[1]))
        else:
            self.reply(404, {"error": "Not found"})

    def do_POST(self):
        if self.headers.get("X-Aqua-Key") != KEY:
            self.reply(401, {"error": "Desktop preview key: preview-only"})
            return
        try:
            size = int(self.headers.get("Content-Length", "0"))
            if not 0 <= size <= 1024:
                raise ValueError()
            args = parse_qs(self.rfile.read(size).decode("ascii"))
            path = urlsplit(self.path).path
            command = path.removeprefix("/api/")
            if path != "/api/" + command:
                self.reply(404, {"error": "Not found"})
                return

            def number(name, minimum, maximum):
                value = args[name][0]
                if not value.isascii() or not value.isdecimal() or len(value) > 9:
                    raise ValueError()
                value = int(value)
                if not minimum <= value <= maximum:
                    raise ValueError()
                return value

            durations = None
            if command == "manual":
                command += f" {number('channel', 0, 3)} {number('duration_ms', 100, 30000)}"
            elif command == "settings":
                durations = [number(f"ms{i}", 100, 30000) for i in range(4)]
                command += " " + " ".join(map(str, durations))
            elif command not in ("arm", "disarm", "start", "stop", "reset", "heartbeat"):
                self.reply(404, {"error": "Not found"})
                return
            response = exchange(command)
            if durations is not None and response.get("ok"):
                SETTINGS.write_text(json.dumps(durations))
            self.reply(200 if response.get("ok") else 409, response)
        except (ValueError, KeyError, UnicodeError):
            self.reply(400, {"error": "Invalid or missing parameters"})
        except OSError:
            self.reply(503, {"error": "Could not persist simulator settings"})


def main():
    global worker
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=8080)
    options = parser.parse_args()
    compiler = shutil.which("g++")
    if not compiler:
        raise SystemExit("g++ is required for the desktop simulator. ESP32 simulation uses Arduino IDE instead.")
    BUILD.mkdir(exist_ok=True)
    binary = BUILD / "aquarelay-simulator"
    subprocess.run([compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", str(ROOT / "tools/simulator.cpp"), "-o", str(binary)], check=True)
    worker = subprocess.Popen([str(binary)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, bufsize=1)
    if SETTINGS.exists():
        try:
            durations = json.loads(SETTINGS.read_text())
            if len(durations) == 4 and all(type(d) is int and 100 <= d <= 30000 for d in durations):
                exchange("settings " + " ".join(map(str, durations)))
        except (ValueError, TypeError):
            pass
    shutdown = threading.Event()

    def tick():
        while not shutdown.wait(0.02):
            try:
                exchange("tick")
            except (RuntimeError, BrokenPipeError):
                break

    ticker = threading.Thread(target=tick, daemon=True)
    ticker.start()
    server = ThreadingHTTPServer(("127.0.0.1", options.port), Handler)
    print(f"SIMULATION ONLY: http://127.0.0.1:{options.port}\nControl key: {KEY}", flush=True)
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        shutdown.set()
        ticker.join(timeout=1)
        worker.terminate()
        worker.wait(timeout=3)


if __name__ == "__main__":
    main()
