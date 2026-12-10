// A line-oriented desktop adapter for the SAME controller used by the ESP32.
// Never touches GPIO. tools/simulate.py supplies a localhost HTTP interface.
#include "../firmware/AquaRelay/ControlCore.h"
#include "../firmware/AquaRelay/BoardConfig.h"
#include <chrono>
#include <iostream>
#include <sstream>
#include <string>
using namespace aquarelay;

int main() {
  ControlCore core;
  Settings settings;
  for (size_t i = 0; i < kChannels; ++i) settings.enabled[i] = board::kPumpPins[i] >= 0;
  core.configure(settings, 0);
  const auto epoch = std::chrono::steady_clock::now();
  std::string line;
  while (std::getline(std::cin, line)) {
    const uint32_t now = static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - epoch).count());
    core.tick(now);
    std::istringstream input(line);
    std::string command; input >> command;
    bool ok = true;
    if (command == "arm") ok = core.arm(now);
    else if (command == "disarm") core.disarm(now);
    else if (command == "start") ok = core.startAutomatic(now);
    else if (command == "stop") core.stop(now);
    else if (command == "reset") ok = core.reset(now);
    else if (command == "heartbeat") core.heartbeat(now);
    else if (command == "manual") {
      int channel = -1; uint32_t duration = 0;
      if (!(input >> channel >> duration)) ok = false;
      else ok = core.startManual(channel, duration, now);
    } else if (command == "settings") {
      Settings next = core.settings();
      for (auto& duration : next.durationMs) if (!(input >> duration)) ok = false;
      if (ok) ok = core.configure(next, now);
    } else if (command != "status" && command != "events" && command != "tick") ok = false;

    if (command == "status") {
      std::cout << "{\"version\":\"" << board::kVersion << "-desktop\",\"hardware_enabled\":false,\"pin_map_valid\":true,\"storage_ready\":true,\"mode\":\""
                << modeName(core.mode()) << "\",\"armed\":" << (core.armed() ? "true" : "false")
                << ",\"active_channel\":" << core.activeChannel() << ",\"remaining_ms\":" << core.remainingMs(now)
                << ",\"uptime_ms\":" << now << ",\"completed_cycles\":" << core.cycles()
                << ",\"free_heap_bytes\":null,\"max_loop_gap_ms\":null,\"clients\":null,\"sensors\":{\"flow\":null,\"quality\":null,\"level\":null},\"channels\":[";
      for (size_t i = 0; i < kChannels; ++i) {
        if (i) std::cout << ',';
        std::cout << "{\"id\":" << i << ",\"pin\":" << board::kPumpPins[i]
                  << ",\"enabled\":" << (core.settings().enabled[i] ? "true" : "false")
                  << ",\"command_on\":" << (core.output(i) ? "true" : "false")
                  << ",\"duration_ms\":" << core.settings().durationMs[i]
                  << ",\"runtime_ms\":" << core.runtimeMs(i) << '}';
      }
      std::cout << "]}";
    } else if (command == "events") {
      std::cout << "{\"events\":[";
      for (size_t i = 0; i < core.logCount(); ++i) {
        const auto& entry = core.log(i);
        if (i) std::cout << ',';
        std::cout << "{\"sequence\":" << entry.sequence << ",\"at_ms\":" << entry.atMs
                  << ",\"event\":\"" << eventName(entry.event) << "\",\"channel\":" << entry.channel << '}';
      }
      std::cout << "]}";
    } else {
      std::cout << (ok ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Command unavailable or invalid parameters\"}");
    }
    std::cout << std::endl;
  }
}
