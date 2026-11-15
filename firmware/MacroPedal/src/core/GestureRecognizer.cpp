#include "GestureRecognizer.h"

#include "Time.h"

namespace macropedal {

const uint32_t GestureRecognizer::kLongPressMs;
const uint32_t GestureRecognizer::kDefaultMultiPressWindowMs;

namespace {

const Gesture kGestureForPresses[] = {kTap, kTap, kDoublePress, kTriplePress};

}  // namespace

GestureRecognizer::GestureRecognizer()
    : windowMs_(0),
      maxPresses_(1),
      longPressOnRelease_(false),
      down_(false),
      presses_(0),
      pressedAtMs_(0),
      ignoreRelease_(false),
      windowOpen_(false),
      windowEndsMs_(0) {
  for (int g = 0; g < kGestureCount; ++g) bound_[g] = false;
}

void GestureRecognizer::configure(const Profile& profile,
                                  bool longPressOnRelease) {
  longPressOnRelease_ = longPressOnRelease;
  for (int g = 0; g < kGestureCount; ++g)
    bound_[g] = profile.actions[g].type != Action::kNone;
  windowMs_ = profile.multiPressWindowMs != 0 ? profile.multiPressWindowMs
                                              : kDefaultMultiPressWindowMs;
  maxPresses_ = bound_[kTriplePress] ? 3 : bound_[kDoublePress] ? 2 : 1;
  presses_ = 0;
  windowOpen_ = false;
  ignoreRelease_ = down_;
}

bool GestureRecognizer::press(uint32_t nowMs, Gesture& gesture) {
  down_ = true;
  // A press arriving as the window closes (before the tick that would have
  // closed it) is too late to join the earlier presses. Deciding them can't
  // also decide this press: a window only opens when multi-press Gestures
  // are bound, so this press needs a window of its own.
  if (windowOpen_ && reached(nowMs, windowEndsMs_)) {
    const bool decided = finish(gesture);
    presses_ = 1;
    pressedAtMs_ = nowMs;
    return decided;
  }
  windowOpen_ = false;
  ++presses_;
  pressedAtMs_ = nowMs;
  const bool mayBecomeLong = presses_ == 1 && bound_[kLongPress];
  if (presses_ < maxPresses_ || mayBecomeLong) return false;
  ignoreRelease_ = true;
  return finish(gesture);
}

bool GestureRecognizer::release(uint32_t nowMs, Gesture& gesture) {
  down_ = false;
  if (ignoreRelease_) {
    ignoreRelease_ = false;
    return false;
  }
  if (presses_ == 0) return false;
  // Held long enough, though no tick fired the Long Press while it was down
  // (a release in the threshold's own millisecond, or a stalled loop).
  if (longPressDue(nowMs)) {
    presses_ = 0;
    return decideAs(kLongPress, gesture);
  }
  if (maxPresses_ == 1) {
    // Only Long Press could have been pending, and it didn't happen.
    return finish(gesture);
  }
  windowOpen_ = true;
  windowEndsMs_ = nowMs + windowMs_;
  return false;
}

bool GestureRecognizer::tick(uint32_t nowMs, Gesture& gesture) {
  if (down_ && !ignoreRelease_ && !longPressOnRelease_ &&
      longPressDue(nowMs)) {
    ignoreRelease_ = true;
    presses_ = 0;
    return decideAs(kLongPress, gesture);
  }
  if (windowOpen_ && reached(nowMs, windowEndsMs_)) return finish(gesture);
  return false;
}

bool GestureRecognizer::longPressDue(uint32_t nowMs) const {
  return presses_ == 1 && bound_[kLongPress] &&
         reached(nowMs, pressedAtMs_ + kLongPressMs);
}

bool GestureRecognizer::finish(Gesture& gesture) {
  const uint8_t presses = presses_;
  presses_ = 0;
  windowOpen_ = false;
  if (presses == 0) return false;
  return decideAs(kGestureForPresses[presses], gesture);
}

bool GestureRecognizer::decideAs(Gesture candidate, Gesture& gesture) {
  if (!bound_[candidate]) return false;
  gesture = candidate;
  return true;
}

}  // namespace macropedal
