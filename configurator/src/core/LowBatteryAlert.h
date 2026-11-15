// Warns once when the Pedal's battery runs low, and not again until it has
// been charged: a reading hovering around the line, or a reconnection, never
// repeats the warning.
#pragma once

#include <QObject>

#include "PedalSession.h"

class LowBatteryAlert : public QObject {
  Q_OBJECT

 public:
  // Below this the battery is low (StatusPanel.qml marks it from 20 % too).
  static constexpr int kLowPercent = 20;
  // At or above this it counts as charged again.
  static constexpr int kChargedPercent = 30;

  explicit LowBatteryAlert(PedalSession& session, QObject* parent = nullptr)
      : QObject(parent), session_(session) {
    connect(&session_, &PedalSession::statusChanged, this, &LowBatteryAlert::check);
  }

 signals:
  void lowBattery(int percent);

 private:
  void check() {
    const int battery = session_.battery();
    if (battery < 0) return;  // unknown says nothing either way
    if (battery >= kChargedPercent) {
      armed_ = true;
    } else if (battery < kLowPercent && armed_) {
      armed_ = false;
      emit lowBattery(battery);
    }
  }

  PedalSession& session_;
  bool armed_ = true;
};
