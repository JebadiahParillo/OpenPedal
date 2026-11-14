#include "Controller.h"

namespace macropedal {

const uint32_t Controller::kDebounceMs;
const uint32_t Controller::kShortcutHoldMs;

namespace {

// True once nowMs has reached targetMs, robust to the millisecond counter
// wrapping around.
bool reached(uint32_t nowMs, uint32_t targetMs) {
  return static_cast<int32_t>(nowMs - targetMs) >= 0;
}

}  // namespace

Controller::Controller(ReportSink& sink, const Shortcut& tapShortcut)
    : sink_(sink),
      tapShortcut_(tapShortcut),
      rawDown_(false),
      down_(false),
      hasAcceptedEdge_(false),
      lastEdgeMs_(0),
      releasePending_(false),
      releaseAtMs_(0) {}

void Controller::pedalChanged(bool down, uint32_t nowMs) {
  rawDown_ = down;
  settle(nowMs);
}

void Controller::tick(uint32_t nowMs) {
  settle(nowMs);
  if (releasePending_ && reached(nowMs, releaseAtMs_)) {
    releasePending_ = false;
    sendRelease();
  }
}

// Leading-edge debounce: the first edge is accepted at once (no added
// latency); further changes are ignored until kDebounceMs has passed, after
// which the Pedal's current level is taken as settled.
void Controller::settle(uint32_t nowMs) {
  if (rawDown_ == down_) return;
  if (hasAcceptedEdge_ && nowMs - lastEdgeMs_ < kDebounceMs) return;
  hasAcceptedEdge_ = true;
  lastEdgeMs_ = nowMs;
  down_ = rawDown_;
  if (down_) onPress(nowMs);
}

void Controller::onPress(uint32_t nowMs) {
  if (releasePending_) sendRelease();
  sendShortcutDown(tapShortcut_);
  releasePending_ = true;
  releaseAtMs_ = nowMs + kShortcutHoldMs;
}

void Controller::sendShortcutDown(const Shortcut& shortcut) {
  KeyboardReport report = {shortcut.modifiers, {shortcut.key, 0, 0, 0, 0, 0}};
  sink_.sendKeyboardReport(report);
}

void Controller::sendRelease() {
  KeyboardReport report = {0, {0, 0, 0, 0, 0, 0}};
  sink_.sendKeyboardReport(report);
}

}  // namespace macropedal
