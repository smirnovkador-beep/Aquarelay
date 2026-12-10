#pragma once
#include <array>
#include <stddef.h>

namespace board {
// Keep this false until GPIOs, active polarity and real wiring are confirmed.
// In simulation no GPIO is initialized or written; configured channels are virtual.
constexpr bool kHardwareEnabled = false;
// PROPOSED assignment, not a claim about existing wiring. -1 disables a channel.
constexpr std::array<int, 4> kPumpPins{{23, 25, 26, -1}};
constexpr bool kActiveHigh = true;
constexpr const char* kVersion = "0.1.0-rc1";

// Conservative allow-list for the original ESP32 (ESP32-WROOM / ESP32-D0WD).
// This is NOT a pin map for ESP32-C3/S3/S2. Check board and attached peripherals.
constexpr bool suitablePin(int pin) {
  return pin == 18 || pin == 19 || pin == 21 || pin == 22 || pin == 23
      || pin == 25 || pin == 26 || pin == 27 || pin == 32 || pin == 33;
}
inline bool validPinMap() {
  bool any = false;
  for (size_t i = 0; i < kPumpPins.size(); ++i) {
    const int pin = kPumpPins[i];
    if (pin == -1) continue;
    if (!suitablePin(pin)) return false;
    any = true;
    for (size_t j = 0; j < i; ++j) if (kPumpPins[j] == pin) return false;
  }
  return any;
}
}
