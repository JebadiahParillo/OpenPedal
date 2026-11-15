// A session timer the test runs by hand: time never passes on its own.
#pragma once

#include "SessionTimer.h"

class FakeSessionTimer : public SessionTimer {
  Q_OBJECT

 public:
  using SessionTimer::SessionTimer;

  void start(int ms) override {
    running = true;
    interval = ms;
    ++starts;
  }
  void stop() override { running = false; }

  // The interval runs out. Returns false (and does nothing) if the timer
  // was not running.
  bool expire() {
    if (!running) return false;
    running = false;
    emit expired();
    return true;
  }

  bool running = false;
  int interval = 0;
  int starts = 0;
};
