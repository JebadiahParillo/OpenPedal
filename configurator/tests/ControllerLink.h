// An in-memory Pedal link to the real Controller core (compiled from
// firmware/MacroPedal/src/core), framed exactly like the board adapter's USB
// serial port: bytes go through the Controller's LineFramer, replies come back
// one line each, and the board adapter's "#" diagnostics are mixed in.
// Replies arrive asynchronously, as they would from a serial port.
#pragma once

#include <QMetaObject>

#include "LineFramer.h"
#include "PedalLink.h"
#include "VirtualController.h"

class ControllerLink : public PedalLink, public VirtualController {
  Q_OBJECT

 public:
  explicit ControllerLink(QObject* parent = nullptr)
      : PedalLink(parent), framer_(macropedal::Controller::kMaxCommandLength) {}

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
              ? QByteArray(macropedal::Controller::kCommandTooLongReply)
              : QByteArray::fromStdString(controller.execute(framer_.line()));
      QMetaObject::invokeMethod(this, [this, reply] {
        if (state() == State::Open) emit lineReceived(reply);
      }, Qt::QueuedConnection);
    }
  }

 private:
  macropedal::LineFramer framer_;
};
