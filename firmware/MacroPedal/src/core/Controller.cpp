#include "Controller.h"

#include <stdlib.h>

#include "Base64.h"
#include "Battery.h"
#include "LegacyConfig.h"
#include "Time.h"

namespace macropedal {

const uint32_t Controller::kDebounceMs;
const uint32_t Controller::kShortcutHoldMs;
const uint32_t Controller::kKeyGapMs;
const uint32_t Controller::kLongPressMs;
const uint32_t Controller::kProfileCycleMs;
const uint32_t Controller::kDefaultMultiPressWindowMs;
const size_t Controller::kMaxCommandLength;
const char Controller::kCommandTooLongReply[] =
    "ERR LIMIT command line is too long";

Controller::Controller(ControllerOutput& output)
    : Controller(output, nullptr) {}

Controller::Controller(ControllerOutput& output, RandomSource& random)
    : Controller(output, &random) {}

Controller::Controller(ControllerOutput& output, RandomSource* random)
    : output_(output),
      fallbackRandom_(0x4D50u),
      random_(random != nullptr ? random : &fallbackRandom_),
      sequence_(kShortcutHoldMs, kKeyGapMs),
      config_(defaultConfig()),
      holdProfile_(false),
      holdShortcut_(),
      holding_(false),
      rawDown_(false),
      down_(false),
      hasAcceptedEdge_(false),
      lastEdgeMs_(0),
      profileCycleEnabled_(false),
      cycleArmed_(false),
      pressedAtMs_(0),
      releasePending_(false),
      releaseAtMs_(0),
      mediaReleasePending_(false),
      mediaReleaseAtMs_(0),
      ignoreWakeRelease_(false),
      idleClockStarted_(false),
      lastActivityMs_(0),
      sleepAccepted_(false),
      batteryKnown_(false),
      batteryPercent_(0) {
  loadActiveProfile();
}

std::string Controller::execute(const std::string& command) {
  static const std::string kPutConfig = "PUT CONFIG ";
  static const std::string kSetActive = "SET ACTIVE ";

  if (command == "VERSION") {
    return std::string("OK VERSION protocol=") +
           std::to_string(kProtocolVersion) + " firmware=" + kFirmwareVersion;
  }
  if (command == "STATUS") {
    return "OK STATUS active=" + std::to_string(config_.activeProfile()) +
           " profiles=" + std::to_string(config_.profileCount()) +
           " battery=" +
           (batteryKnown_ ? std::to_string(batteryPercent_) : "unknown") +
           " firmware=" + kFirmwareVersion;
  }
  if (command == "RESET") return resetToDefaults();
  if (command == "FORGET") {
    output_.forgetPairing();
    return "OK";
  }
  if (command == "GET CONFIG") {
    return "OK CONFIG " +
           base64Encode(config_.bytes().data(), config_.bytes().size());
  }
  if (command.compare(0, kPutConfig.size(), kPutConfig) == 0) {
    return putConfig(command.substr(kPutConfig.size()));
  }
  if (command.compare(0, kSetActive.size(), kSetActive) == 0) {
    return setActiveProfile(command.substr(kSetActive.size()));
  }
  // Echo only the start, so a garbled PUT isn't sent straight back.
  return "ERR UNKNOWN_COMMAND " + command.substr(0, 32);
}

std::string Controller::putConfig(const std::string& payload) {
  std::vector<uint8_t> blob;
  if (!base64Decode(payload, blob))
    return "ERR FORMAT configuration is not valid base64";
  ConfigError error;
  if (!config_.replaceWith(blob, &error))
    return std::string("ERR ") + errorCodeName(error.code) + " " +
           error.message;
  loadActiveProfile();
  return saveAndReply();
}

std::string Controller::setActiveProfile(const std::string& argument) {
  if (argument.empty() || argument.size() > 3 ||
      argument.find_first_not_of("0123456789") != std::string::npos)
    return "ERR FORMAT expected SET ACTIVE <profile index>";
  const unsigned long index = strtoul(argument.c_str(), nullptr, 10);
  if (index >= config_.profileCount())
    return "ERR RANGE Profile " + argument + " does not exist";
  if (index == config_.activeProfile()) return "OK";
  config_.setActiveProfile(static_cast<uint8_t>(index));
  loadActiveProfile();
  return saveAndReply();
}

std::string Controller::resetToDefaults() {
  config_ = StoredConfig(defaultConfig());
  loadActiveProfile();
  return saveAndReply();
}

bool Controller::save() {
  const std::vector<uint8_t>& bytes = config_.bytes();
  return output_.saveConfig(bytes.data(), bytes.size());
}

std::string Controller::saveAndReply() {
  if (save()) return "OK";
  return "ERR STORAGE the change is in use but could not be saved to flash";
}

bool Controller::loadSavedConfig(const uint8_t* data, size_t length) {
  std::vector<uint8_t> blob(data, data + length);
  if (!config_.replaceWith(blob, nullptr)) return false;
  loadActiveProfile();
  return true;
}

bool Controller::migrateLegacyConfig(const std::string& text) {
  Shortcut shortcut;
  if (!parseLegacyShortcut(text, shortcut)) return false;
  Config config = defaultConfig();
  Profile& profile = config.profiles[config.settings.defaultProfile];
  for (int g = 0; g < kGestureCount; ++g) profile.actions[g] = Action();
  Action& tap = profile.actions[kTap];
  tap.type = Action::kShortcut;
  tap.shortcut = shortcut;
  config_ = StoredConfig(config);
  loadActiveProfile();
  return save();
}

// A Sequence in progress is stopped and a held key released first: they
// belong to the Profile being replaced. A Pedal still down when a Hold
// Profile becomes active presses nothing until its next press.
void Controller::loadActiveProfile() {
  stopSequence();
  endHold();
  // A press already down is dropped by the recognizer, so it can't cycle
  // either.
  cycleArmed_ = false;
  activeProfile_ = config_.decodeProfile(config_.activeProfile());
  profileCycleEnabled_ = config_.profileCycleEnabled();
  holdProfile_ = false;
  for (int g = 0; g < kGestureCount; ++g) {
    const Action& action = activeProfile_.actions[g];
    if (action.type != Action::kHold) continue;
    holdProfile_ = true;
    holdShortcut_ = action.shortcut;
  }
  // A Hold Profile recognises no Gestures. The recognizer still sees the
  // edges (reporting nothing), so it knows whether the Pedal is down when
  // the next Profile is loaded.
  gestures_.configure(holdProfile_ ? Profile() : activeProfile_,
                      profileCycleActive());
}

bool Controller::profileCycleActive() const {
  return profileCycleEnabled_ && !holdProfile_;
}

bool Controller::profileCycleDue(uint32_t nowMs) const {
  return cycleArmed_ && profileCycleActive() &&
         elapsed(nowMs, pressedAtMs_, kProfileCycleMs);
}

// Steps to the next Profile, wrapping. Loading it makes the recognizer drop
// the press (still down), so its release is no Gesture in either Profile.
// The new Profile stays active even if saving it fails.
void Controller::cycleProfile() {
  const uint8_t count = config_.profileCount();
  const uint8_t next =
      static_cast<uint8_t>((config_.activeProfile() + 1) % count);
  if (next != config_.activeProfile()) {
    config_.setActiveProfile(next);
    save();
  }
  // Reloaded even when it is the same Profile, to forget the press.
  loadActiveProfile();
  output_.blinkProfileNumber(static_cast<uint8_t>(next + 1));
}

void Controller::start(bool pedalDown, uint32_t nowMs) {
  rawDown_ = pedalDown;
  down_ = pedalDown;
  if (pedalDown) {
    // Taken as settled now, so bounce as the press ends is not a new press.
    hasAcceptedEdge_ = true;
    lastEdgeMs_ = nowMs;
    ignoreWakeRelease_ = true;
  }
  startIdleClock(nowMs);
}

void Controller::startIdleClock(uint32_t nowMs) {
  idleClockStarted_ = true;
  lastActivityMs_ = nowMs;
  sleepAccepted_ = false;
}

void Controller::batteryMeasured(uint16_t millivolts) {
  const uint8_t percent = batteryPercent(millivolts);
  if (batteryKnown_ && percent == batteryPercent_) return;
  batteryKnown_ = true;
  batteryPercent_ = percent;
  output_.reportBatteryLevel(percent);
}

void Controller::pedalChanged(bool down, uint32_t nowMs) {
  rawDown_ = down;
  settle(nowMs);
}

void Controller::linkLost() { endHold(); }

void Controller::tick(uint32_t nowMs) {
  settle(nowMs);
  if (down_ && profileCycleDue(nowMs)) cycleProfile();
  Gesture gesture;
  if (gestures_.tick(nowMs, gesture)) perform(gesture, nowMs);
  advanceSequence(nowMs);
  if (releasePending_ && reached(nowMs, releaseAtMs_)) {
    releasePending_ = false;
    sendRelease();
  }
  if (mediaReleasePending_ && reached(nowMs, mediaReleaseAtMs_)) {
    mediaReleasePending_ = false;
    output_.sendConsumerReport(0);
  }
  sleepIfIdle(nowMs);
}

// Something is still in progress: the Pedal is down (which includes any
// Hold), a Gesture is undecided, a Shortcut's or Media Key's release
// report is still to be sent, or a Sequence is playing. Sleep waits for all of them, so it never
// cuts a Sequence off or leaves a held key down.
bool Controller::busy() const {
  return rawDown_ || down_ || holding_ || gestures_.waiting() ||
         releasePending_ || mediaReleasePending_ || sequence_.playing();
}

void Controller::sleepIfIdle(uint32_t nowMs) {
  if (!idleClockStarted_) startIdleClock(nowMs);
  const uint32_t timeoutMs = config_.idleTimeoutMs();
  if (timeoutMs == 0 || sleepAccepted_ || busy()) return;
  if (!elapsed(nowMs, lastActivityMs_, timeoutMs)) return;
  sleepAccepted_ = output_.requestSleep();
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
  startIdleClock(nowMs);
  if (ignoreWakeRelease_) {
    // The wake press ends; the recognizer never saw it begin.
    ignoreWakeRelease_ = false;
    return;
  }
  if (down_) {
    cycleArmed_ = true;
    pressedAtMs_ = nowMs;
  } else {
    // Held long enough, though no tick cycled while it was down.
    if (profileCycleDue(nowMs)) cycleProfile();
    cycleArmed_ = false;
  }
  Gesture gesture;
  const bool recognised = down_ ? gestures_.press(nowMs, gesture)
                                : gestures_.release(nowMs, gesture);
  if (holdProfile_) {
    // The key follows the foot, with no Gesture recognition delay.
    if (down_)
      startHold();
    else
      endHold();
    return;
  }
  if (recognised) perform(gesture, nowMs);
}

void Controller::startHold() {
  // A Shortcut's release still pending (from the previous Profile) would
  // otherwise let go of the held key early.
  releasePending_ = false;
  sendShortcutDown(holdShortcut_);
  holding_ = true;
}

void Controller::endHold() {
  if (!holding_) return;
  holding_ = false;
  sendRelease();
}

void Controller::perform(Gesture gesture, uint32_t nowMs) {
  // A Gesture while a Sequence plays stops the Sequence and does nothing
  // else: a stomp is how to cut a long Sequence short, and its own Action
  // would land in the middle of half-typed text.
  if (sequence_.playing()) {
    stopSequence();
    return;
  }
  const Action& action = activeProfile_.actions[gesture];
  switch (action.type) {
    case Action::kShortcut:
      if (releasePending_) sendRelease();
      sendShortcutDown(action.shortcut);
      releasePending_ = true;
      releaseAtMs_ = nowMs + kShortcutHoldMs;
      break;
    case Action::kSequence: {
      // A Shortcut still down is released first, and the Sequence's first
      // key waits kKeyGapMs so the release is seen.
      uint32_t startMs = nowMs;
      if (releasePending_) {
        releasePending_ = false;
        sendRelease();
        startMs = nowMs + kKeyGapMs;
      }
      sequence_.start(action.steps,
                      activeProfile_.pauseVariation ? random_ : nullptr,
                      startMs);
      advanceSequence(nowMs);
      break;
    }
    case Action::kMediaKey:
      sendMediaKey(action.mediaKey, nowMs);
      break;
    case Action::kNone:
    case Action::kHold:  // run by settle(): never a recognised Gesture
      break;
  }
}

// Presses a Media Key and releases it kShortcutHoldMs later. Gestures come
// further apart than that, but a key still down would be released first.
void Controller::sendMediaKey(uint16_t usage, uint32_t nowMs) {
  if (mediaReleasePending_) output_.sendConsumerReport(0);
  output_.sendConsumerReport(usage);
  mediaReleasePending_ = true;
  mediaReleaseAtMs_ = nowMs + kShortcutHoldMs;
}

void Controller::advanceSequence(uint32_t nowMs) {
  KeyboardReport report;
  if (sequence_.advance(nowMs, report)) output_.sendKeyboardReport(report);
}

void Controller::stopSequence() {
  KeyboardReport release;
  if (sequence_.stop(release)) output_.sendKeyboardReport(release);
}

void Controller::sendShortcutDown(const Shortcut& shortcut) {
  output_.sendKeyboardReport(keyDownReport(shortcut));
}

void Controller::sendRelease() { output_.sendKeyboardReport(releaseReport()); }

}  // namespace macropedal
