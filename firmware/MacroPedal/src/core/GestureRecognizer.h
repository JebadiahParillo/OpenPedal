// Turns debounced Pedal presses and releases into Gestures: Tap, Long Press,
// Double Press and Triple Press. Portable C++11; time is always passed in.
//
// It only waits when it has to. Given which Gestures the Active Profile binds:
// - A press may be the start of a Double or Triple Press only if one is
//   bound; otherwise there is no Multi-press Window.
// - A press may become a Long Press only if Long Press is bound.
// - With neither, a Tap is recognised on the press itself, with no delay.
// - With only Long Press bound, a Tap is recognised on the release.
// - Once the press count reaches the most presses any bound Gesture needs,
//   that Gesture is recognised on the press, without waiting for the window.
// - Otherwise the Gesture is decided when the Multi-press Window after the
//   last release closes with no further press.
// Only bound Gestures are ever reported; a decided but unbound Gesture (two
// presses when only Tap and Triple Press are bound, say) is dropped.
#pragma once

#include <stdint.h>

#include "Config.h"

namespace macropedal {

class GestureRecognizer {
 public:
  // A first press held this long is a Long Press (when Long Press is bound).
  static const uint32_t kLongPressMs = 500;
  // Multi-press Window used when the Profile does not override it.
  static const uint32_t kDefaultMultiPressWindowMs = 300;

  GestureRecognizer();

  // Takes which Gestures the Profile binds and its Multi-press Window, and
  // forgets any undecided Gesture. If the Pedal is down, that press is
  // ignored until it is released. With longPressOnRelease, a Long Press is
  // recognised when the press held past kLongPressMs ends rather than while
  // it is still down (so a longer hold can mean something else).
  void configure(const Profile& profile, bool longPressOnRelease = false);

  // Feed the debounced Pedal state and a periodic tick. Each call recognises
  // at most one Gesture: it returns true and sets `gesture` when it does.
  bool press(uint32_t nowMs, Gesture& gesture);
  bool release(uint32_t nowMs, Gesture& gesture);
  bool tick(uint32_t nowMs, Gesture& gesture);

  // True while released presses wait for the Multi-press Window to close.
  bool waiting() const { return windowOpen_; }

 private:
  // Ends the undecided Gesture by its press count; true if that is bound.
  bool finish(Gesture& gesture);
  // The first press has been held for the Long Press threshold.
  bool longPressDue(uint32_t nowMs) const;
  bool decideAs(Gesture candidate, Gesture& gesture);

  bool bound_[kGestureCount];
  uint32_t windowMs_;
  uint8_t maxPresses_;  // most presses any bound Gesture needs (1 to 3)
  bool longPressOnRelease_;

  bool down_;
  uint8_t presses_;     // presses so far in the undecided Gesture
  uint32_t pressedAtMs_;
  bool ignoreRelease_;  // the current press already ended its Gesture
  bool windowOpen_;
  uint32_t windowEndsMs_;
};

}  // namespace macropedal
