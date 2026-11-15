// The real Controller core (compiled from firmware/MacroPedal/src/core) with
// a recording board: the in-memory test links put a transport in front of it.
#pragma once

#include <vector>

#include "Controller.h"

class VirtualController : private macropedal::ControllerOutput {
 public:
  VirtualController() : controller(*this) {}
  VirtualController(const VirtualController&) = delete;
  VirtualController& operator=(const VirtualController&) = delete;

  // Taps the Pedal and returns the keyboard reports the Controller sent.
  // Runs long enough for a Tap that waits for the Multi-press Window (as in
  // the out-of-box Default Profile, which binds Double Press) to be sent.
  std::vector<macropedal::KeyboardReport> tap() { return press(80, 600); }

  // Presses the Pedal for downMs, then lets the Controller run until runMs
  // after the press began, and returns the keyboard reports it sent. Each
  // press's reports and consumer usages replace the last press's.
  std::vector<macropedal::KeyboardReport> press(uint32_t downMs, uint32_t runMs) {
    keyboard.clear();
    consumer.clear();
    for (uint32_t t = 0; t <= runMs; ++t) {
      if (t == 0) controller.pedalChanged(true, nowMs_ + t);
      if (t == downMs) controller.pedalChanged(false, nowMs_ + t);
      controller.tick(nowMs_ + t);
      if (t == downMs - 1) keyboardWhileDown = keyboard;
    }
    nowMs_ += runMs + 1000;
    return keyboard;
  }

  // Leaves the Pedal alone for ms, ticking the Controller every 10 ms.
  void idle(uint32_t ms) {
    for (uint32_t t = 0; t <= ms; t += 10) controller.tick(nowMs_ + t);
    nowMs_ += ms + 10;
  }

  macropedal::Controller controller;
  std::vector<macropedal::KeyboardReport> keyboard;
  // The keyboard reports sent before the last press's release.
  std::vector<macropedal::KeyboardReport> keyboardWhileDown;
  std::vector<uint16_t> consumer;  // consumer-control usages, 0 = release
  std::vector<std::vector<uint8_t>> flash;  // every saved configuration
  int sleepRequests = 0;
  int pairingsForgotten = 0;
  std::vector<uint8_t> blinks;  // Profile numbers blinked, 1-based

 private:
  void sendKeyboardReport(const macropedal::KeyboardReport& report) override {
    keyboard.push_back(report);
  }
  void sendConsumerReport(uint16_t usage) override { consumer.push_back(usage); }
  bool saveConfig(const uint8_t* data, size_t length) override {
    flash.emplace_back(data, data + length);
    return true;
  }
  bool requestSleep() override {  // stays awake, like on USB
    ++sleepRequests;
    return false;
  }
  void reportBatteryLevel(uint8_t) override {}
  void forgetPairing() override { ++pairingsForgotten; }
  void blinkProfileNumber(uint8_t number) override { blinks.push_back(number); }

  uint32_t nowMs_ = 1000;
};
