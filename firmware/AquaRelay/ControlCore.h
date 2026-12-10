#pragma once
#include <array>
#include <stddef.h>
#include <stdint.h>

namespace aquarelay {
constexpr size_t kChannels = 4;
constexpr uint32_t kMaxRunMs = 30000;
constexpr uint32_t kLeaseMs = 6000;
constexpr uint32_t kGapMs = 750;
enum class Mode { Idle, Automatic, Manual, Stopped };
enum class Event { Boot, Armed, Disarmed, AutoStart, ManualStart, StageStart,
                   StageEnd, Complete, Stop, LinkLost, Reset, Settings };
inline const char* modeName(Mode mode) {
  switch (mode) {
    case Mode::Automatic: return "automatic";
    case Mode::Manual: return "manual";
    case Mode::Stopped: return "stopped";
    default: return "idle";
  }
}
inline const char* eventName(Event event) {
  switch (event) {
    case Event::Boot: return "boot";
    case Event::Armed: return "armed";
    case Event::Disarmed: return "disarmed";
    case Event::AutoStart: return "cycle_started";
    case Event::ManualStart: return "manual_started";
    case Event::StageStart: return "channel_on_command";
    case Event::StageEnd: return "channel_off_command";
    case Event::Complete: return "completed";
    case Event::Stop: return "stop_latched";
    case Event::LinkLost: return "heartbeat_lost";
    case Event::Reset: return "stop_reset";
    case Event::Settings: return "settings_changed";
  }
  return "unknown";
}
struct Settings {
  std::array<bool, kChannels> enabled{{true, true, true, true}};
  std::array<uint32_t, kChannels> durationMs{{3000, 3000, 3000, 3000}};
};
struct LogEntry { uint32_t sequence = 0, atMs = 0; Event event = Event::Boot; int channel = -1; };

// Platform-independent state machine. Hardware outputs are applied by the adapter.
// Every time input is uint32_t millis(); subtraction is wrap-safe for these intervals.
class ControlCore {
 public:
  static constexpr size_t kLogCapacity = 48;
  ControlCore() { record(Event::Boot, 0); }
  bool configure(const Settings& settings, uint32_t now) {
    if (busy() || armed_) return false;
    for (size_t i = 0; i < kChannels; ++i)
      if (settings.durationMs[i] < 100 || settings.durationMs[i] > kMaxRunMs) return false;
    settings_ = settings;
    record(Event::Settings, now);
    return true;
  }
  bool arm(uint32_t now) {
    if (mode_ != Mode::Idle) return false;
    armed_ = true;
    lastHeartbeat_ = now;
    record(Event::Armed, now);
    return true;
  }
  void disarm(uint32_t now) {
    account(now);
    turnOff(now);
    armed_ = false;
    if (mode_ != Mode::Stopped) mode_ = Mode::Idle;
    record(Event::Disarmed, now);
  }
  void heartbeat(uint32_t now) { lastHeartbeat_ = now; }
  bool startAutomatic(uint32_t now) {
    expireLease(now);
    if (!armed_ || mode_ != Mode::Idle) return false;
    int first = nextEnabled(-1);
    if (first < 0) return false;
    mode_ = Mode::Automatic;
    record(Event::AutoStart, now);
    beginChannel(first, settings_.durationMs[first], now);
    return true;
  }
  bool startManual(int channel, uint32_t durationMs, uint32_t now) {
    expireLease(now);
    if (!armed_ || mode_ != Mode::Idle || channel < 0 || channel >= int(kChannels)
        || !settings_.enabled[channel] || durationMs < 100 || durationMs > kMaxRunMs) return false;
    mode_ = Mode::Manual;
    record(Event::ManualStart, now, channel);
    beginChannel(channel, durationMs, now);
    return true;
  }
  void stop(uint32_t now, Event reason = Event::Stop) {
    account(now);
    turnOff(now);
    armed_ = false;
    mode_ = Mode::Stopped;
    record(reason, now);
  }
  bool reset(uint32_t now) {
    if (mode_ != Mode::Stopped) return false;
    mode_ = Mode::Idle;
    armed_ = false;
    record(Event::Reset, now);
    return true;
  }
  void tick(uint32_t now) {
    account(now);
    expireLease(now);
    if (!busy()) return;
    if (active_ >= 0 && uint32_t(now - startedAt_) >= targetMs_) {
      const int completed = active_;
      turnOff(now);
      if (mode_ == Mode::Manual) { finish(now); return; }
      pending_ = nextEnabled(completed);
      if (pending_ < 0) { ++cycles_; finish(now); return; }
      gapStarted_ = now;
    } else if (active_ < 0 && pending_ >= 0 && uint32_t(now - gapStarted_) >= kGapMs) {
      const int channel = pending_;
      beginChannel(channel, settings_.durationMs[channel], now);
    }
  }
  Mode mode() const { return mode_; }
  bool armed() const { return armed_; }
  bool busy() const { return mode_ == Mode::Automatic || mode_ == Mode::Manual; }
  int activeChannel() const { return active_; }
  bool output(size_t channel) const { return channel < kChannels && active_ == int(channel) && busy() && armed_; }
  uint32_t remainingMs(uint32_t now) const {
    if (active_ < 0) return 0;
    uint32_t elapsed = now - startedAt_;
    return elapsed >= targetMs_ ? 0 : targetMs_ - elapsed;
  }
  uint64_t runtimeMs(size_t channel) const { return channel < kChannels ? runtime_[channel] : 0; }
  uint32_t cycles() const { return cycles_; }
  const Settings& settings() const { return settings_; }
  size_t logCount() const { return logCount_; }
  const LogEntry& log(size_t oldestIndex) const {
    return logs_[(logHead_ + kLogCapacity - logCount_ + oldestIndex) % kLogCapacity];
  }
 private:
  Settings settings_;
  Mode mode_ = Mode::Idle;
  bool armed_ = false;
  int active_ = -1, pending_ = -1;
  uint32_t startedAt_ = 0, targetMs_ = 0, gapStarted_ = 0, lastHeartbeat_ = 0, accountedAt_ = 0;
  uint32_t cycles_ = 0, sequence_ = 0;
  std::array<uint64_t, kChannels> runtime_{};
  std::array<LogEntry, kLogCapacity> logs_{};
  size_t logHead_ = 0, logCount_ = 0;
  void record(Event event, uint32_t now, int channel = -1) {
    logs_[logHead_] = LogEntry{++sequence_, now, event, channel};
    logHead_ = (logHead_ + 1) % kLogCapacity;
    if (logCount_ < kLogCapacity) ++logCount_;
  }
  int nextEnabled(int after) const {
    for (int i = after + 1; i < int(kChannels); ++i) if (settings_.enabled[i]) return i;
    return -1;
  }
  void account(uint32_t now) {
    if (active_ >= 0) runtime_[active_] += uint32_t(now - accountedAt_);
    accountedAt_ = now;
  }
  void beginChannel(int channel, uint32_t durationMs, uint32_t now) {
    active_ = channel;
    pending_ = -1;
    startedAt_ = accountedAt_ = now;
    targetMs_ = durationMs;
    record(Event::StageStart, now, channel);
  }
  void turnOff(uint32_t now) {
    if (active_ >= 0) record(Event::StageEnd, now, active_);
    active_ = pending_ = -1;
  }
  void finish(uint32_t now) { mode_ = Mode::Idle; record(Event::Complete, now); }
  void expireLease(uint32_t now) {
    if (armed_ && uint32_t(now - lastHeartbeat_) >= kLeaseMs) stop(now, Event::LinkLost);
  }
};
}  // namespace aquarelay
