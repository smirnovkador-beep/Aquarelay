#include "../firmware/AquaRelay/ControlCore.h"
#include <assert.h>
#include <iostream>
using namespace aquarelay;

int main() {
  {
    ControlCore c;
    assert(!c.armed() && c.activeChannel() == -1);
    assert(!c.startAutomatic(0));
    assert(!c.startManual(0, 1000, 0));
    assert(c.arm(0));
    assert(c.startAutomatic(0));
    assert(c.output(0));
    assert(!c.output(1));
    assert(!c.startManual(1, 1000, 0));
    assert(!c.configure(Settings{}, 0));
    c.tick(3000);
    assert(c.activeChannel() == -1);
    c.heartbeat(3000);
    c.tick(3749);
    assert(c.activeChannel() == -1);
    c.tick(3750);
    assert(c.output(1));
    c.stop(4000);
    assert(c.mode() == Mode::Stopped && !c.output(1));
    assert(!c.arm(4000) && !c.startAutomatic(4000));
    assert(c.reset(4000));
    assert(!c.armed());
    assert(c.runtimeMs(0) == 3000 && c.runtimeMs(1) == 250);
  }
  {
    ControlCore c; Settings s;
    s.enabled = {{false, true, false, true}};
    s.durationMs = {{100, 100, 100, 100}};
    assert(c.configure(s, 0));
    c.arm(0); c.startAutomatic(0);
    assert(c.output(1));
    c.tick(100); c.tick(850);
    assert(c.output(3));
    c.tick(950);
    assert(c.mode() == Mode::Idle && c.cycles() == 1 && c.activeChannel() == -1);
    assert(c.runtimeMs(1) == 100 && c.runtimeMs(3) == 100);
  }
  {
    ControlCore c;
    c.arm(0); c.startManual(0, kMaxRunMs, 0);
    c.tick(kLeaseMs - 1); assert(c.output(0));
    c.tick(kLeaseMs); assert(!c.output(0));
    assert(c.mode() == Mode::Stopped);
    assert(c.log(c.logCount()-1).event == Event::LinkLost);
    c.heartbeat(kLeaseMs + 1);
    assert(!c.startAutomatic(kLeaseMs + 1));
  }
  {
    ControlCore c;
    c.arm(0);
    assert(!c.startAutomatic(kLeaseMs)); // stale lease cannot start outputs
    assert(c.mode() == Mode::Stopped);
  }
  {
    ControlCore c; Settings s;
    s.durationMs[0] = kMaxRunMs + 1; assert(!c.configure(s, 0));
    s.durationMs[0] = 0; assert(!c.configure(s, 0));
    s = Settings{}; s.enabled.fill(false); assert(c.configure(s, 0));
    c.arm(0); assert(!c.startAutomatic(0)); assert(!c.startManual(0, 1000, 0));
  }
  {
    ControlCore c; c.arm(0);
    assert(!c.startManual(-1, 1000, 0));
    assert(!c.startManual(4, 1000, 0));
    assert(!c.startManual(0, 99, 0));
    assert(!c.startManual(0, kMaxRunMs+1, 0));
    assert(c.startManual(0, 1000, 0)); c.tick(1000);
    assert(c.mode() == Mode::Idle && c.cycles() == 0);
    assert(c.runtimeMs(0) == 1000);
  }
  {
    ControlCore c; const uint32_t start = UINT32_MAX - 500;
    c.arm(start); c.startManual(0, 1000, start);
    c.tick(start + 999U); assert(c.output(0));
    c.tick(start + 1000U); assert(!c.output(0));
    assert(c.runtimeMs(0) == 1000);
  }
  {
    ControlCore c; c.arm(UINT32_MAX - 100);
    c.tick(uint32_t(UINT32_MAX - 100) + kLeaseMs);
    assert(c.mode() == Mode::Stopped);
  }
  {
    ControlCore c; c.arm(0); c.startAutomatic(0); c.tick(3000);
    c.disarm(3100); c.heartbeat(3800); c.tick(3800);
    assert(c.mode() == Mode::Idle && c.activeChannel() == -1);
  }
  {
    ControlCore c;
    for (uint32_t t = 0; t < 100; ++t) { c.arm(t); c.disarm(t); }
    assert(c.logCount() == ControlCore::kLogCapacity);
    for (size_t i = 1; i < c.logCount(); ++i)
      assert(c.log(i).sequence == c.log(i-1).sequence + 1);
  }
  std::cout << "10 control scenarios passed\n";
}
