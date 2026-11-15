// Keeps the Configurator connected to the Pedal from the tray, so automatic
// switching keeps working without the window:
// - Once a connection has worked, it is remembered (enabled), made again at
//   the next launch, and retried every kRetryMs after the link drops (a
//   Pedal on battery Sleeps, then wakes on a press).
// - Disconnecting by hand, or the Bluetooth link dropping after the
//   Controller forgot its pairings, forgets it until the next successful
//   connection.
// - A Controller that speaks another protocol version is not retried.
#pragma once

#include <QObject>

#include "PedalSession.h"
#include "SessionTimer.h"

class AutoConnect : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool enabled READ enabled NOTIFY enabledChanged)

 public:
  static constexpr int kRetryMs = 60 * 1000;

  // enabled: whether a connection worked last time (the app remembers it).
  AutoConnect(PedalSession& session, SessionTimer& retry, bool enabled,
              QObject* parent = nullptr);

  bool enabled() const { return enabled_; }

  // At launch: connects if a connection worked last time.
  void start();
  // The user asks to connect, or to disconnect.
  Q_INVOKABLE void connectNow();
  Q_INVOKABLE void disconnectNow();

 signals:
  void enabledChanged();

 private:
  void onSessionStateChanged();
  void setEnabled(bool enabled);

  PedalSession& session_;
  SessionTimer& retry_;
  bool enabled_;
};
