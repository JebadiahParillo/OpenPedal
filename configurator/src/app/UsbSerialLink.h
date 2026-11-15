// The Pedal link over USB serial (the Controller's CDC port, 115200 baud),
// on QSerialPort.
#pragma once

#include <QByteArray>
#include <QSerialPort>
#include <QVariantList>

#include "PedalLink.h"

class UsbSerialLink : public PedalLink {
  Q_OBJECT
  Q_PROPERTY(QString portName READ portName WRITE setPortName NOTIFY portNameChanged)

 public:
  explicit UsbSerialLink(QObject* parent = nullptr);

  // The serial ports on this computer, as {portName, label} maps, with the
  // ones that look like a XIAO first.
  Q_INVOKABLE QVariantList availablePorts() const;

  QString portName() const { return portName_; }
  void setPortName(const QString& name);

  void open() override;
  void close() override;
  void sendLine(const QByteArray& line) override;

 signals:
  void portNameChanged();

 private:
  void onReadyRead();
  void onError(QSerialPort::SerialPortError error);

  QString portName_;
  QSerialPort port_;
  QByteArray buffer_;
};
