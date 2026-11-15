// How the Configurator reaches the Pedal: over Bluetooth, or over USB serial
// as the fallback. Switching is only possible while disconnected.
#pragma once

#include <QObject>

#include "BluetoothLink.h"
#include "SwitchablePedalLink.h"
#include "UsbSerialLink.h"

class PedalConnection : public QObject {
  Q_OBJECT
  Q_PROPERTY(Transport transport READ transport WRITE setTransport NOTIFY transportChanged)

 public:
  enum Transport { Bluetooth, Usb };
  Q_ENUM(Transport)

  PedalConnection(SwitchablePedalLink& link, BluetoothLink& bluetooth, UsbSerialLink& usb,
                  QObject* parent = nullptr)
      : QObject(parent), link_(link), bluetooth_(bluetooth), usb_(usb) {
    link_.setLink(&bluetooth_);
  }

  Transport transport() const { return transport_; }
  void setTransport(Transport transport) {
    if (transport == transport_) return;
    PedalLink* chosen =
        transport == Bluetooth ? static_cast<PedalLink*>(&bluetooth_) : &usb_;
    if (!link_.setLink(chosen)) return;  // connected: keep the current one
    transport_ = transport;
    emit transportChanged();
  }

 signals:
  void transportChanged();

 private:
  SwitchablePedalLink& link_;
  BluetoothLink& bluetooth_;
  UsbSerialLink& usb_;
  Transport transport_ = Bluetooth;
};
