#include "SequencePlayer.h"

#include "Time.h"
#include "UsLayout.h"

namespace macropedal {

const uint32_t SequencePlayer::kPauseVariationPercent;

namespace {

KeyboardReport keyDownReport(const Shortcut& key) {
  KeyboardReport report = {key.modifiers, {key.key, 0, 0, 0, 0, 0}};
  return report;
}

KeyboardReport releaseReport() {
  KeyboardReport report = {0, {0, 0, 0, 0, 0, 0}};
  return report;
}

}  // namespace

SequencePlayer::SequencePlayer(RandomSource& random, uint32_t holdMs,
                               uint32_t gapMs)
    : random_(random),
      holdMs_(holdMs),
      gapMs_(gapMs),
      steps_(nullptr),
      pauseVariation_(false),
      step_(0),
      char_(0),
      keyDown_(false),
      pausing_(false),
      nextAtMs_(0) {}

void SequencePlayer::start(const std::vector<SequenceStep>& steps,
                           bool pauseVariation, uint32_t nowMs) {
  steps_ = &steps;
  pauseVariation_ = pauseVariation;
  step_ = 0;
  char_ = 0;
  keyDown_ = false;
  pausing_ = false;
  nextAtMs_ = nowMs;
  finishIfDone();
}

bool SequencePlayer::stop(KeyboardReport& release) {
  const bool wasDown = keyDown_;
  steps_ = nullptr;
  keyDown_ = false;
  pausing_ = false;
  if (wasDown) release = releaseReport();
  return wasDown;
}

bool SequencePlayer::advance(uint32_t nowMs, KeyboardReport& report) {
  if (steps_ == nullptr || !reached(nowMs, nextAtMs_)) return false;

  if (keyDown_) {
    keyDown_ = false;
    nextAtMs_ = nowMs + gapMs_;
    report = releaseReport();
    finishIfDone();
    return true;
  }

  const std::vector<SequenceStep>& steps = *steps_;
  while (step_ < steps.size()) {
    const SequenceStep& step = steps[step_];
    Shortcut key;
    switch (step.type) {
      case SequenceStep::kPause:
        if (!pausing_) {
          pausing_ = true;
          nextAtMs_ = nowMs + pauseDuration(step.pauseMs);
        }
        if (!reached(nowMs, nextAtMs_)) return false;
        pausing_ = false;
        ++step_;
        continue;
      case SequenceStep::kShortcut:
        key = step.shortcut;
        ++step_;
        break;
      case SequenceStep::kText: {
        const bool typeable =
            char_ < step.text.size() && usLayoutKey(step.text[char_], key);
        if (char_ < step.text.size()) ++char_;
        if (char_ >= step.text.size()) {
          char_ = 0;
          ++step_;
        }
        if (!typeable) continue;  // skipped: no US-layout key types it
        break;
      }
      default:
        ++step_;
        continue;
    }
    keyDown_ = true;
    nextAtMs_ = nowMs + holdMs_;
    report = keyDownReport(key);
    return true;
  }
  steps_ = nullptr;
  return false;
}

// Playback ends as soon as the last key is released: nothing is left to send.
void SequencePlayer::finishIfDone() {
  if (steps_ != nullptr && !keyDown_ && step_ >= steps_->size())
    steps_ = nullptr;
}

uint32_t SequencePlayer::pauseDuration(uint16_t pauseMs) {
  const uint32_t spread = pauseMs * kPauseVariationPercent / 100;
  if (!pauseVariation_ || spread == 0) return pauseMs;
  return pauseMs - spread + random_.next() % (2 * spread + 1);
}

}  // namespace macropedal
