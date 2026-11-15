// The Pedal link port: a line-based channel to the Controller's configuration
// protocol. Adapters implement it over USB serial and Bluetooth LE;
// tests implement it with fakes. The Configurator core depends only on this.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>

class PedalLink : public QObject {
  Q_OBJECT

 public:
  enum class State { Closed, Opening, Open };
  Q_ENUM(State)

  using QObject::QObject;

  State state() const { return state_; }

  // Starts opening the link; stateChanged reports the outcome. A failure to
  // open emits errorOccurred and returns to Closed.
  virtual void open() = 0;
  virtual void close() = 0;
  // Sends one command line. The adapter adds the line terminator.
  virtual void sendLine(const QByteArray& line) = 0;

 signals:
  void stateChanged(PedalLink::State state);
  // One whole line from the Controller, without its terminator. Replies and
  // diagnostics (lines starting with '#') both arrive here.
  void lineReceived(const QByteArray& line);
  // Part of a command reached the Controller, or part of a reply arrived. A
  // slow link (BLE at the default MTU) reports each chunk, so the session can
  // tell a long transfer from a Controller that stopped answering.
  void transferProgress();
  // Something went wrong on the link, in words for people.
  void errorOccurred(const QString& message);

 protected:
  void setState(State state);

 private:
  State state_ = State::Closed;
};
