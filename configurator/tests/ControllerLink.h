// An in-memory Pedal link to the real Controller core (compiled from
// firmware/MacroPedal/src/core), framed exactly like the board adapter's USB
// serial port: bytes go through the Controller's LineFramer, replies come back
// one line each, and the board adapter's "#" diagnostics are mixed in.
// Replies arrive asynchronously, as they would from a serial port.
#pragma once

#include <QMetaObject>

#include "Controller.h"
#include "LineFramer.h"
#include "PedalLink.h"

class ControllerLink : public PedalLink, private macropedal::ControllerOutput {
  Q_OBJECT

 public:
  explicit ControllerLink(QObject* parent = nullptr)
      : PedalLink(parent),
        controller(*this),
        framer_(macropedal::Controller::kMaxCommandLength) {}

  void open() override {
    setState(State::Opening);
    QMetaObject::invokeMethod(this, [this] {
      setState(State::Open);
      emit lineReceived("# MacroPedal ready");
    }, Qt::QueuedConnection);
  }
  void close() override { setState(State::Closed); }

  void sendLine(const QByteArray& line) override {
    const QByteArray bytes = line + "\r\n";
    for (char c : bytes) {
      if (!framer_.push(c)) continue;
      const QByteArray reply =
          framer_.overflowed()
              ? QByteArray("ERR LIMIT command line is too long")
              : QByteArray::fromStdString(controller.execute(framer_.line()));
      QMetaObject::invokeMethod(this, [this, reply] {
        if (state() == State::Open) emit lineReceived(reply);
      }, Qt::QueuedConnection);
    }
  }

  // Taps the Pedal and returns the keyboard reports the Controller sent.
  std::vector<macropedal::KeyboardReport> tap() {
    keyboard.clear();
    for (uint32_t t = 0; t <= 300; ++t) {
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
  bool saveConfig(const uint8_t* data, size_t length) override {
    flash.emplace_back(data, data + length);
    return true;
  }
  bool requestSleep() override { return false; }  // stays awake, like on USB
  void reportBatteryLevel(uint8_t) override {}
  void forgetPairing() override {}

  macropedal::LineFramer framer_;
  uint32_t nowMs_ = 1000;
};
