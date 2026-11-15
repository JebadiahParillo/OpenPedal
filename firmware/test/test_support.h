// Shared fakes and helpers for Controller core tests.
#pragma once

#include <stddef.h>

#include <string>
#include <vector>

#include "Base64.h"
#include "Config.h"
#include "Controller.h"

namespace testsupport {

using namespace macropedal;

// Records everything the Controller emits, in order.
struct RecordingOutput : ControllerOutput {
  std::vector<KeyboardReport> keyboard;
  std::vector<uint16_t> consumer;  // consumer-control usages; 0 = released
  std::vector<std::vector<uint8_t> > saves;
  size_t sleepRequests = 0;  // requests made, accepted or not
  std::vector<uint8_t> batteryLevels;
  size_t forgetRequests = 0;
  std::vector<uint8_t> blinks;  // Profile numbers the LED was asked to blink
  bool flashBroken = false;   // when true, every save fails
  bool declineSleep = false;  // when true, every Sleep request is declined

  void sendKeyboardReport(const KeyboardReport& report) override {
    keyboard.push_back(report);
  }
  void sendConsumerReport(uint16_t usage) override {
    consumer.push_back(usage);
  }
  bool saveConfig(const uint8_t* data, size_t length) override {
    if (flashBroken) return false;
    saves.push_back(std::vector<uint8_t>(data, data + length));
    return true;
  }
  bool requestSleep() override {
    ++sleepRequests;
    return !declineSleep;
  }
  void reportBatteryLevel(uint8_t percent) override {
    batteryLevels.push_back(percent);
  }
  void forgetPairing() override { ++forgetRequests; }
  void blinkProfileNumber(uint8_t number) override { blinks.push_back(number); }
};

inline bool isRelease(const KeyboardReport& report) {
  if (report.modifiers != 0) return false;
  for (uint8_t key : report.keys)
    if (key != 0) return false;
  return true;
}

struct PedalEdge {
  bool down;
  uint32_t atMs;
};

// Drives the Controller like the board adapter does: time only moves forward,
// the core is ticked every millisecond, and each edge arrives at its time.
template <size_t N>
void play(Controller& controller, const PedalEdge (&edges)[N], uint32_t startMs,
          uint32_t endMs) {
  size_t next = 0;
  for (uint32_t t = startMs; t <= endMs; ++t) {
    while (next < N && edges[next].atMs == t) {
      controller.pedalChanged(edges[next].down, t);
      ++next;
    }
    controller.tick(t);
  }
}

// Taps the Pedal once and returns the reports it produced.
inline std::vector<KeyboardReport> tapOnce(Controller& controller,
                                           RecordingOutput& output,
                                           uint32_t atMs) {
  const size_t before = output.keyboard.size();
  const PedalEdge tap[] = {{true, atMs}, {false, atMs + 80}};
  play(controller, tap, atMs, atMs + 300);
  return std::vector<KeyboardReport>(output.keyboard.begin() + before,
                                     output.keyboard.end());
}

const uint8_t kKeyK = 0x0E;      // HID usage for 'K'
const uint8_t kKeyEnter = 0x28;  // HID usage for Enter

inline Shortcut shortcut(uint8_t modifiers, uint8_t key) {
  Shortcut s;
  s.modifiers = modifiers;
  s.key = key;
  return s;
}

inline Action shortcutAction(uint8_t modifiers, uint8_t key) {
  Action action;
  action.type = Action::kShortcut;
  action.shortcut = shortcut(modifiers, key);
  return action;
}

inline Action mediaKeyAction(uint16_t usage) {
  Action action;
  action.type = Action::kMediaKey;
  action.mediaKey = usage;
  return action;
}

inline SequenceStep textStep(const std::string& text) {
  SequenceStep step;
  step.type = SequenceStep::kText;
  step.text = text;
  return step;
}

inline Profile profileWithTap(const std::string& name, const Action& tap) {
  Profile profile;
  profile.name = name;
  profile.actions[kTap] = tap;
  return profile;
}

// Two Profiles: 0 taps Ctrl+Shift+M, 1 taps Alt+K. Profile 0 is active.
inline Config twoProfileConfig() {
  Config config;
  config.profiles.push_back(profileWithTap(
      "Desktop", shortcutAction(kModLeftCtrl | kModLeftShift, kKeyM)));
  config.profiles.push_back(
      profileWithTap("Elden Ring", shortcutAction(kModLeftAlt, kKeyK)));
  return config;
}

inline std::string putCommand(const Config& config) {
  const std::vector<uint8_t> blob = encodeConfig(config);
  return "PUT CONFIG " + base64Encode(blob.data(), blob.size());
}

}  // namespace testsupport
