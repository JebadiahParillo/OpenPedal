#include "AutoConnect.h"

AutoConnect::AutoConnect(PedalSession& session, SessionTimer& retry, bool enabled,
                         QObject* parent)
    : QObject(parent), session_(session), retry_(retry), enabled_(enabled) {
  connect(&session_, &PedalSession::stateChanged, this,
          &AutoConnect::onSessionStateChanged);
  // The protocol warning arrives just after the link closes: an
  // incompatible Controller is not worth retrying until one of them updates.
  connect(&session_, &PedalSession::statusChanged, this, [this] {
    if (!session_.protocolWarning().isEmpty()) retry_.stop();
  });
  connect(&retry_, &SessionTimer::expired, this, [this] {
    if (enabled_) session_.connectToPedal();
  });
}

void AutoConnect::start() {
  if (enabled_) session_.connectToPedal();
}

void AutoConnect::connectNow() {
  retry_.stop();
  session_.connectToPedal();
}

void AutoConnect::disconnectNow() {
  setEnabled(false);
  retry_.stop();
  session_.disconnectFromPedal();
}

void AutoConnect::onSessionStateChanged() {
  switch (session_.state()) {
    case PedalSession::State::Ready:
      retry_.stop();
      setEnabled(true);
      break;
    case PedalSession::State::Disconnected:
      // The Controller no longer knows this PC: retrying would only fail.
      if (session_.droppedAfterForget()) {
        retry_.stop();
        setEnabled(false);
        break;
      }
      if (enabled_ && session_.protocolWarning().isEmpty()) retry_.start(kRetryMs);
      break;
    default:
      break;
  }
}

void AutoConnect::setEnabled(bool enabled) {
  if (enabled == enabled_) return;
  enabled_ = enabled;
  emit enabledChanged();
}
