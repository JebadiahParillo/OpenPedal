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
  std::vector<macropedal::KeyboardReport> tap() {
    keyboard.clear();
    for (uint32_t t = 0; t <= 600; ++t) {
      if (t == 0) controller.pedalChanged(true, nowMs_ + t);
      if (t == 80) controller.pedalChanged(false, nowMs_ + t);
      controller.tick(nowMs_ + t);
    }
    nowMs_ += 1000;
    return keyboard;
  }

  macropedal::Controller controller;
  std::vector<macropedal::KeyboardReport> keyboard;
  std::vector<std::vector<uint8_t>> flash;  // every saved configuration

 private:
  void sendKeyboardReport(const macropedal::KeyboardReport& report) override {
    keyboard.push_back(report);
  }
  void sendConsumerReport(uint16_t) override {}
  bool saveConfig(const uint8_t* data, size_t length) override {
    flash.emplace_back(data, data + length);
    return true;
  }
  bool requestSleep() override { return false; }  // stays awake, like on USB
  void reportBatteryLevel(uint8_t) override {}
  void forgetPairing() override {}
  void blinkProfileNumber(uint8_t) override {}

  uint32_t nowMs_ = 1000;
};
