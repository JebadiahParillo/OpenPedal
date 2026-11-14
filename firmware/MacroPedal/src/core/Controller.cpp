#include "Controller.h"

#include <stdlib.h>

#include "Base64.h"
#include "LegacyConfig.h"
#include "Time.h"

namespace macropedal {

const uint32_t Controller::kDebounceMs;
const uint32_t Controller::kShortcutHoldMs;
const uint32_t Controller::kLongPressMs;
const uint32_t Controller::kDefaultMultiPressWindowMs;
const size_t Controller::kMaxCommandLength;

Controller::Controller(ControllerOutput& output)
    : output_(output),
      config_(defaultConfig()),
      rawDown_(false),
      down_(false),
      hasAcceptedEdge_(false),
      lastEdgeMs_(0),
      releasePending_(false),
      releaseAtMs_(0) {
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
           " battery=unknown firmware=" + kFirmwareVersion;
  }
  if (command == "RESET") return resetToDefaults();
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
  Action& tap = config.profiles[config.settings.defaultProfile].actions[kTap];
  tap.type = Action::kShortcut;
  tap.shortcut = shortcut;
  config_ = StoredConfig(config);
  loadActiveProfile();
  return save();
}

void Controller::loadActiveProfile() {
  activeProfile_ = config_.decodeProfile(config_.activeProfile());
  bool bound[kGestureCount];
  for (int g = 0; g < kGestureCount; ++g)
    bound[g] = activeProfile_.actions[g].type != Action::kNone;
  const uint32_t window = activeProfile_.multiPressWindowMs != 0
                              ? activeProfile_.multiPressWindowMs
                              : kDefaultMultiPressWindowMs;
  gestures_.configure(bound, window);
}

void Controller::pedalChanged(bool down, uint32_t nowMs) {
  rawDown_ = down;
  settle(nowMs);
}

void Controller::tick(uint32_t nowMs) {
  settle(nowMs);
  Gesture gesture;
  if (gestures_.tick(nowMs, gesture)) onGesture(gesture, nowMs);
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
  Gesture gesture;
  const bool recognised = down_ ? gestures_.press(nowMs, gesture)
                                : gestures_.release(nowMs, gesture);
  if (recognised) onGesture(gesture, nowMs);
}

void Controller::onGesture(Gesture gesture, uint32_t nowMs) {
  perform(activeProfile_.actions[gesture], nowMs);
}

void Controller::perform(const Action& action, uint32_t nowMs) {
  switch (action.type) {
    case Action::kShortcut:
      if (releasePending_) sendRelease();
      sendShortcutDown(action.shortcut);
      releasePending_ = true;
      releaseAtMs_ = nowMs + kShortcutHoldMs;
      break;
    case Action::kNone:
    case Action::kSequence:  // ticket 04
    case Action::kHold:      // ticket 05
    case Action::kMediaKey:  // ticket 06
      break;
  }
}

void Controller::sendShortcutDown(const Shortcut& shortcut) {
  KeyboardReport report = {shortcut.modifiers, {shortcut.key, 0, 0, 0, 0, 0}};
  output_.sendKeyboardReport(report);
}

void Controller::sendRelease() {
  KeyboardReport report = {0, {0, 0, 0, 0, 0, 0}};
  output_.sendKeyboardReport(report);
}

}  // namespace macropedal
