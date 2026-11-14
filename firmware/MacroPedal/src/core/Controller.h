// The Controller core: turns timestamped Pedal edges and ticks into HID
// reports. Portable C++11 with no Arduino, Bluefruit, filesystem or timer
// dependencies; time is always passed in. It never blocks.
#pragma once

#include <stdint.h>

#include "Hid.h"

namespace macropedal {

// Where the core sends the reports it produces. The board adapter implements
// this with Bluefruit HID; host tests implement it with a recorder.
class ReportSink {
 public:
  virtual void sendKeyboardReport(const KeyboardReport& report) = 0;

 protected:
  ~ReportSink() {}
};

class Controller {
 public:
  // Edges closer together than this after an accepted edge are contact bounce.
  static const uint32_t kDebounceMs = 30;
  // How long a Shortcut's keys stay down before the release report, long
  // enough for games that poll key state once per frame to see the press.
  static const uint32_t kShortcutHoldMs = 40;

  Controller(ReportSink& sink, const Shortcut& tapShortcut);

  // The raw Pedal level changed (true = pressed) at time nowMs.
  void pedalChanged(bool down, uint32_t nowMs);
  // Periodic tick with the current time; advances timed behaviour.
  void tick(uint32_t nowMs);

 private:
  void settle(uint32_t nowMs);
  void onPress(uint32_t nowMs);
  void sendShortcutDown(const Shortcut& shortcut);
  void sendRelease();

  ReportSink& sink_;
  Shortcut tapShortcut_;

  bool rawDown_;
  bool down_;
  bool hasAcceptedEdge_;
  uint32_t lastEdgeMs_;

  bool releasePending_;
  uint32_t releaseAtMs_;
};

}  // namespace macropedal
