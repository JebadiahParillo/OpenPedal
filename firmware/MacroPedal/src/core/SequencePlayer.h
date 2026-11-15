// Plays a Sequence's steps one HID report at a time, advanced by ticks, so
// the Controller never blocks while a Sequence runs.
// Portable C++11: no Arduino dependencies.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "Config.h"
#include "Hid.h"
#include "Random.h"

namespace macropedal {

// Timing of each key a Sequence presses (a Shortcut step, or one character of
// a text step):
//   key down, held holdMs, release, then gapMs before the next step.
// A Pause step waits its duration (varied by up to ±15% when variation is
// on) before the next step starts. Every interval is measured from the tick
// on which the previous report was actually sent, so a late tick never
// shortens a key press. At most one report is produced per tick.
class SequencePlayer {
 public:
  // Pause variation: each Pause is scaled by a random factor within this
  // percentage either way.
  static const uint32_t kPauseVariationPercent = 15;

  SequencePlayer(uint32_t holdMs, uint32_t gapMs);

  // Starts playing steps, which must stay alive and unchanged until the
  // Sequence finishes or is stopped (they are not copied: a Sequence can
  // hold 64 steps of 128 characters). The first step is due at startMs;
  // call advance() then to send its key. pauseVariation varies each Pause,
  // or is null for exact Pauses.
  void start(const std::vector<SequenceStep>& steps,
             RandomSource* pauseVariation, uint32_t startMs);

  // Advances to nowMs. Returns true with the report to send, if one is due.
  bool advance(uint32_t nowMs, KeyboardReport& report);

  // Abandons the Sequence. Returns true with a release report if a key was
  // down and must be released.
  bool stop(KeyboardReport& release);

  bool playing() const { return steps_ != nullptr; }

 private:
  uint32_t pauseDuration(uint16_t pauseMs);
  void finishIfDone();

  const uint32_t holdMs_;
  const uint32_t gapMs_;

  const std::vector<SequenceStep>* steps_;  // null when not playing
  RandomSource* variation_;  // null: Pauses are exact
  size_t step_;
  size_t char_;      // next character of a text step
  bool keyDown_;
  bool pausing_;
  uint32_t nextAtMs_;  // when the next thing is due
};

}  // namespace macropedal
