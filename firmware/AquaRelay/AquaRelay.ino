#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <esp_system.h>
#include "BoardConfig.h"
#include "ControlCore.h"
#include "WebAssets.h"

using namespace aquarelay;
WebServer server(80);
Preferences preferences;
ControlCore controller;
String controlKey;
bool pinMapValid = false;
bool storageReady = false;
bool networkReady = false;
uint32_t maxLoopGapMs = 0, previousLoopMs = 0;
const char* collectedHeaders[] = {"X-Aqua-Key"};

void applyOutputs() {
  if (!board::kHardwareEnabled || !pinMapValid) return;
  for (size_t i = 0; i < kChannels; ++i) {
    if (board::kPumpPins[i] < 0) continue;
    const bool on = controller.output(i);
    digitalWrite(board::kPumpPins[i], on == board::kActiveHigh ? HIGH : LOW);
  }
}

String randomHex(size_t words) {
  String value;
  for (size_t i = 0; i < words; ++i) {
    char buffer[9];
    snprintf(buffer, sizeof(buffer), "%08lx", static_cast<unsigned long>(esp_random()));
    value += buffer;
  }
  return value;
}

void jsonResponse(int status, const String& body) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.send(status, "application/json; charset=utf-8", body);
}
void result(bool ok, const char* error = "Command unavailable in this state") {
  applyOutputs();
  if (ok) jsonResponse(200, "{\"ok\":true}");
  else jsonResponse(409, String("{\"ok\":false,\"error\":\"") + error + "\"}");
}
bool authorized() {
  if (!server.hasHeader("X-Aqua-Key") || server.header("X-Aqua-Key") != controlKey) {
    jsonResponse(401, "{\"ok\":false,\"error\":\"Enter the control key from Serial Monitor\"}");
    return false;
  }
  return true;
}
bool unsignedArgument(const char* name, uint32_t minimum, uint32_t maximum, uint32_t& value) {
  if (!server.hasArg(name)) return false;
  const String input = server.arg(name);
  if (input.length() == 0 || input.length() > 9) return false;
  uint32_t parsed = 0;
  for (size_t i = 0; i < input.length(); ++i) {
    if (input[i] < '0' || input[i] > '9') return false;
    parsed = parsed * 10 + static_cast<uint32_t>(input[i] - '0');
  }
  if (parsed < minimum || parsed > maximum) return false;
  value = parsed;
  return true;
}
void invalidArguments() { jsonResponse(400, "{\"ok\":false,\"error\":\"Invalid or missing parameters\"}"); }

void sendStatus() {
  const uint32_t now = millis();
  controller.tick(now);
  applyOutputs();
  String body;
  body.reserve(1800);
  body = "{\"version\":\"";
  body += board::kVersion;
  body += "\",\"hardware_enabled\":";
  body += board::kHardwareEnabled ? "true" : "false";
  body += ",\"pin_map_valid\":"; body += pinMapValid ? "true" : "false";
  body += ",\"storage_ready\":"; body += storageReady ? "true" : "false";
  body += ",\"mode\":\""; body += modeName(controller.mode());
  body += "\",\"armed\":"; body += controller.armed() ? "true" : "false";
  body += ",\"active_channel\":"; body += controller.activeChannel();
  body += ",\"remaining_ms\":"; body += controller.remainingMs(now);
  body += ",\"uptime_ms\":"; body += now;
  body += ",\"completed_cycles\":"; body += controller.cycles();
  body += ",\"free_heap_bytes\":"; body += ESP.getFreeHeap();
  body += ",\"max_loop_gap_ms\":"; body += maxLoopGapMs;
  body += ",\"clients\":"; body += WiFi.softAPgetStationNum();
  body += ",\"sensors\":{\"flow\":null,\"quality\":null,\"level\":null},\"channels\":[";
  for (size_t i = 0; i < kChannels; ++i) {
    if (i) body += ',';
    body += "{\"id\":"; body += static_cast<unsigned int>(i);
    body += ",\"pin\":"; body += board::kPumpPins[i];
    body += ",\"enabled\":"; body += controller.settings().enabled[i] ? "true" : "false";
    body += ",\"command_on\":"; body += controller.output(i) ? "true" : "false";
    body += ",\"duration_ms\":"; body += controller.settings().durationMs[i];
    char runtime[24];
    snprintf(runtime, sizeof(runtime), "%llu", static_cast<unsigned long long>(controller.runtimeMs(i)));
    body += ",\"runtime_ms\":"; body += runtime;
    body += '}';
  }
  body += "]}";
  jsonResponse(200, body);
}

void sendEvents() {
  String body = "{\"events\":[";
  for (size_t i = 0; i < controller.logCount(); ++i) {
    const auto& entry = controller.log(i);
    if (i) body += ',';
    body += "{\"sequence\":"; body += entry.sequence;
    body += ",\"at_ms\":"; body += entry.atMs;
    body += ",\"event\":\""; body += eventName(entry.event);
    body += "\",\"channel\":"; body += entry.channel;
    body += '}';
  }
  body += "]}";
  jsonResponse(200, body);
}

void saveSettings() {
  if (!authorized()) return;
  if (controller.armed() || controller.busy()) { result(false, "Disarm before changing timings"); return; }
  Settings next = controller.settings();
  for (size_t i = 0; i < kChannels; ++i) {
    const String name = "ms" + String(static_cast<unsigned int>(i));
    if (!unsignedArgument(name.c_str(), 100, kMaxRunMs, next.durationMs[i])) { invalidArguments(); return; }
  }
  if (!storageReady) { jsonResponse(503, "{\"error\":\"Settings storage unavailable\"}"); return; }
  // One NVS blob: schema followed by all four values. Never persist armed/running state.
  uint32_t stored[5] = {1, next.durationMs[0], next.durationMs[1], next.durationMs[2], next.durationMs[3]};
  if (preferences.putBytes("timings", stored, sizeof(stored)) != sizeof(stored)) {
    jsonResponse(503, "{\"error\":\"Could not save timings\"}"); return;
  }
  result(controller.configure(next, millis()));
}

void configureRoutes() {
  server.collectHeaders(collectedHeaders, 1);
  server.on("/", HTTP_GET, [] {
    server.sendHeader("X-Content-Type-Options", "nosniff");
    server.sendHeader("Cache-Control", "no-cache");
    server.send_P(200, "text/html; charset=utf-8", WEB_INDEX);
  });
  server.on("/api/status", HTTP_GET, sendStatus);
  server.on("/api/events", HTTP_GET, sendEvents);
  server.on("/api/heartbeat", HTTP_POST, [] {
    if (!authorized()) return;
    // Process an expired lease BEFORE accepting a late heartbeat.
    controller.tick(millis());
    controller.heartbeat(millis());
    result(true);
  });
  server.on("/api/arm", HTTP_POST, [] {
    if (!authorized()) return;
    controller.tick(millis());
    result(pinMapValid && controller.arm(millis()), "Check GPIO mapping or reset the stop latch first");
  });
  server.on("/api/disarm", HTTP_POST, [] {
    if (!authorized()) return;
    controller.disarm(millis()); result(true);
  });
  server.on("/api/start", HTTP_POST, [] {
    if (!authorized()) return;
    result(controller.startAutomatic(millis()));
  });
  server.on("/api/manual", HTTP_POST, [] {
    if (!authorized()) return;
    uint32_t channel, duration;
    if (!unsignedArgument("channel", 0, kChannels - 1, channel)
        || !unsignedArgument("duration_ms", 100, kMaxRunMs, duration)) { invalidArguments(); return; }
    result(controller.startManual(static_cast<int>(channel), duration, millis()));
  });
  server.on("/api/stop", HTTP_POST, [] {
    if (!authorized()) return;
    controller.stop(millis()); result(true);
  });
  server.on("/api/reset", HTTP_POST, [] {
    if (!authorized()) return;
    result(controller.reset(millis()));
  });
  server.on("/api/settings", HTTP_POST, saveSettings);
  server.onNotFound([] { jsonResponse(404, "{\"error\":\"Not found\"}"); });
}

void setup() {
  // Drive configured outputs inactive before networking, only after map validation.
  pinMapValid = board::validPinMap();
  if (board::kHardwareEnabled && pinMapValid) {
    for (int pin : board::kPumpPins) {
      if (pin < 0) continue;
      digitalWrite(pin, board::kActiveHigh ? LOW : HIGH);
      pinMode(pin, OUTPUT);
      digitalWrite(pin, board::kActiveHigh ? LOW : HIGH);
    }
  }
  Serial.begin(115200);
  Settings settings;
  for (size_t i = 0; i < kChannels; ++i) settings.enabled[i] = board::kPumpPins[i] >= 0;
  storageReady = preferences.begin("aquarelay", false);
  if (storageReady && preferences.getBytesLength("timings") == sizeof(uint32_t) * 5) {
    uint32_t stored[5] = {};
    if (preferences.getBytes("timings", stored, sizeof(stored)) == sizeof(stored) && stored[0] == 1) {
      bool valid = true;
      for (size_t i = 1; i < 5; ++i) if (stored[i] < 100 || stored[i] > kMaxRunMs) valid = false;
      if (valid) for (size_t i = 0; i < kChannels; ++i) settings.durationMs[i] = stored[i + 1];
    }
  }
  controller.configure(settings, millis());
  WiFi.mode(WIFI_AP);
  const String ssid = "AquaRelay-" + randomHex(1).substring(0, 4);
  const String wifiPassword = randomHex(2);
  controlKey = randomHex(4);
  networkReady = WiFi.softAP(ssid.c_str(), wifiPassword.c_str(), 1, 0, 2);
  Serial.println("\nAquaRelay controller " + String(board::kVersion));
  Serial.println(board::kHardwareEnabled ? "HARDWARE mode (unverified until bench test)" : "SIMULATION: no GPIO output");
  Serial.println("Wi-Fi: " + ssid);
  Serial.println("Wi-Fi password (changes on reboot): " + wifiPassword);
  Serial.println("Control key (changes on reboot): " + controlKey);
  if (networkReady) {
    Serial.println("Dashboard: http://" + WiFi.softAPIP().toString());
    configureRoutes(); server.begin();
  } else {
    controller.stop(millis());
    Serial.println("Access point failed; outputs remain off.");
  }
  if (!pinMapValid) Serial.println("Invalid pin map: arming blocked.");
  previousLoopMs = millis();
}

void loop() {
  const uint32_t now = millis();
  const uint32_t gap = now - previousLoopMs;
  previousLoopMs = now;
  if (gap > maxLoopGapMs) maxLoopGapMs = gap;
  controller.tick(now);
  applyOutputs();
  if (networkReady) server.handleClient();
  controller.tick(millis());
  applyOutputs();
  delay(1); // yield to ESP32 networking; no blocking stage delays
}
