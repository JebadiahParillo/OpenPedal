#include "UsbSerialLink.h"

#include <QSerialPortInfo>
#include <QVariantMap>

#include <algorithm>

namespace {

// Seeed Studio's USB vendor ID, which the XIAO nRF52840 reports.
const quint16 kSeeedVendorId = 0x2886;

// The Controller's longest line is about 11 KB; anything much longer without
// a newline is noise, not a reply.
const qsizetype kMaxLineBytes = 64 * 1024;

}  // namespace

UsbSerialLink::UsbSerialLink(QObject* parent) : PedalLink(parent) {
  connect(&port_, &QSerialPort::readyRead, this, &UsbSerialLink::onReadyRead);
  connect(&port_, &QSerialPort::errorOccurred, this, &UsbSerialLink::onError);
}

QVariantList UsbSerialLink::availablePorts() const {
  QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
  std::stable_sort(ports.begin(), ports.end(),
                   [](const QSerialPortInfo& a, const QSerialPortInfo& b) {
                     return (a.vendorIdentifier() == kSeeedVendorId) >
                            (b.vendorIdentifier() == kSeeedVendorId);
                   });
  QVariantList list;
  for (const QSerialPortInfo& info : ports) {
    const QString label = info.description().isEmpty()
                              ? info.portName()
                              : QStringLiteral("%1 – %2").arg(info.portName(), info.description());
    list.append(QVariantMap{{QStringLiteral("portName"), info.portName()},
                            {QStringLiteral("label"), label}});
  }
  return list;
}

void UsbSerialLink::setPortName(const QString& name) {
  if (name == portName_) return;
  portName_ = name;
  emit portNameChanged();
}

void UsbSerialLink::open() {
  if (state() != State::Closed) return;
  if (portName_.isEmpty()) {
    emit errorOccurred(tr("Choose the Controller's serial port first."));
    return;
  }
  setState(State::Opening);
  buffer_.clear();
  port_.setPortName(portName_);
  port_.setBaudRate(QSerialPort::Baud115200);
  if (!port_.open(QIODevice::ReadWrite)) {
    emit errorOccurred(tr("Could not open %1: %2").arg(portName_, port_.errorString()));
    setState(State::Closed);
    return;
  }
  // The Controller's USB serial only talks to a host that raised DTR.
  port_.setDataTerminalReady(true);
  setState(State::Open);
}

void UsbSerialLink::close() {
  port_.close();
  buffer_.clear();
  setState(State::Closed);
}

void UsbSerialLink::sendLine(const QByteArray& line) {
  if (state() != State::Open) return;
  port_.write(line + "\r\n");
}

void UsbSerialLink::onReadyRead() {
  buffer_.append(port_.readAll());
  qsizetype newline;
  while ((newline = buffer_.indexOf('\n')) >= 0) {
    QByteArray line = buffer_.left(newline);
    buffer_.remove(0, newline + 1);
    if (line.endsWith('\r')) line.chop(1);
    emit lineReceived(line);
    if (state() != State::Open) return;  // a handler closed the link
  }
  if (buffer_.size() > kMaxLineBytes) buffer_.clear();
}

void UsbSerialLink::onError(QSerialPort::SerialPortError error) {
  // Open failures are reported by open(); these are failures of an open port,
  // such as the Controller being unplugged.
  if (error == QSerialPort::NoError || error == QSerialPort::TimeoutError ||
      state() != State::Open)
    return;
  emit errorOccurred(tr("%1: %2").arg(portName_, port_.errorString()));
  close();
}
