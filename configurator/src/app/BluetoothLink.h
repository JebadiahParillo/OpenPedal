// The Pedal link over Bluetooth LE, on Qt Bluetooth (the WinRT backend on
// Windows). It finds the paired Controller, connects, subscribes to the Reply
// characteristic and then carries commands as chunks; the framing itself is
// the core's (ChunkedPedalLink). See "BLE transport" in
// docs/configuration-protocol.md.
//
// It never waits on its own: every step ends in a signal, and the session's
// open timeout gives up on a Controller that is asleep or out of range.
#pragma once

#include <QBluetoothDeviceInfo>
#include <QLowEnergyCharacteristic>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include <QPointer>

#include "ChunkedPedalLink.h"

class QBluetoothDeviceDiscoveryAgent;

class BluetoothLink : public ChunkedPedalLink {
  Q_OBJECT
  Q_PROPERTY(bool available READ available CONSTANT)
  Q_PROPERTY(QString unavailableReason READ unavailableReason CONSTANT)
  Q_PROPERTY(QString controllerName READ controllerName NOTIFY controllerChanged)

 public:
  explicit BluetoothLink(QObject* parent = nullptr);
  ~BluetoothLink() override;

  // Whether this computer and this build can use Bluetooth LE at all.
  bool available() const { return unavailableReason_.isEmpty(); }
  QString unavailableReason() const { return unavailableReason_; }
  // The Controller last found, as "MacroPedal (address)"; empty before that.
  QString controllerName() const;

  void open() override;
  void close() override;

 signals:
  void controllerChanged();

 protected:
  int maxChunkSize() const override;
  void writeChunk(const QByteArray& chunk) override;

 private:
  void startDiscovery();
  void onDeviceDiscovered(const QBluetoothDeviceInfo& info);
  void onDiscoveryFinished();
  void connectTo(const QBluetoothDeviceInfo& info);
  void onServicesDiscovered();
  void onServiceStateChanged(QLowEnergyService::ServiceState state);
  void onDescriptorWritten(const QLowEnergyDescriptor& descriptor, const QByteArray& value);
  void onCharacteristicChanged(const QLowEnergyCharacteristic& characteristic,
                               const QByteArray& value);
  void onControllerError(QLowEnergyController::Error error);
  void onServiceError(QLowEnergyService::ServiceError error);
  void onDisconnected();
  // Gives up: reports why, tears down and closes.
  void fail(const QString& message);
  void tearDown();

  QString unavailableReason_;
  QBluetoothDeviceDiscoveryAgent* discovery_ = nullptr;
  QBluetoothDeviceInfo found_;  // the Controller last found
  QPointer<QLowEnergyController> controller_;
  QPointer<QLowEnergyService> service_;
  QLowEnergyCharacteristic command_;
  QLowEnergyCharacteristic reply_;
};
