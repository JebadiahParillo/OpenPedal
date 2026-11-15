// The clock the Configurator core waits on: a one-shot timer, so tests can
// run time by hand (FakeSessionTimer) while the app uses a real QTimer.
#pragma once

#include <QObject>
#include <QTimer>

class SessionTimer : public QObject {
  Q_OBJECT

 public:
  using QObject::QObject;

  // (Re)starts the timer: expired() follows after ms, unless stopped or
  // started again first.
  virtual void start(int ms) = 0;
  virtual void stop() = 0;

 signals:
  void expired();
};

// A SessionTimer on a single-shot QTimer.
class QtSessionTimer final : public SessionTimer {
  Q_OBJECT

 public:
  explicit QtSessionTimer(QObject* parent = nullptr) : SessionTimer(parent) {
    timer_.setSingleShot(true);
    connect(&timer_, &QTimer::timeout, this, &SessionTimer::expired);
  }

  void start(int ms) override { timer_.start(ms); }
  void stop() override { timer_.stop(); }

 private:
  QTimer timer_;
};
