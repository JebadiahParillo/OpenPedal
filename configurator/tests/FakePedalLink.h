// A scripted Pedal link: the test decides when it opens, what the Controller
// replies and when the link drops, and inspects what the core sent.
#pragma once

#include <QByteArrayList>

#include "PedalLink.h"

class FakePedalLink : public PedalLink {
  Q_OBJECT

 public:
  using PedalLink::PedalLink;

  void open() override {
    ++openRequests;
    if (!refuseToOpen.isEmpty()) {
      emit errorOccurred(refuseToOpen);  // fails at once, never opening
      return;
    }
    setState(State::Opening);
  }
  void close() override { setState(State::Closed); }
  void sendLine(const QByteArray& line) override { sent.append(line); }

  // --- Test controls ---
  void finishOpening() { setState(State::Open); }
  void failOpening(const QString& message) {
    emit errorOccurred(message);
    setState(State::Closed);
  }
  void drop() { setState(State::Closed); }
  void receive(const QByteArray& line) { emit lineReceived(line); }
  // Part of a command reached the Controller (as a BLE link reports).
  void progress() { emit transferProgress(); }

  // Removes and returns the oldest line the core sent ("" if none).
  QByteArray takeSent() { return sent.isEmpty() ? QByteArray() : sent.takeFirst(); }

  QByteArrayList sent;
  int openRequests = 0;
  QString refuseToOpen;  // when set, open() fails at once with this message
};
