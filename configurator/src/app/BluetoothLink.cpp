#include "BluetoothLink.h"

#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothLocalDevice>
#include <QBluetoothUuid>
#include <QLowEnergyDescriptor>

namespace {

// docs/configuration-protocol.md, "BLE transport".
const QBluetoothUuid kServiceUuid(QStringLiteral("979b09a5-916e-47ea-98fe-139533006b52"));
const QBluetoothUuid kCommandUuid(QStringLiteral("5d64ef6b-eb4e-44a2-a818-e85625bfe0c3"));
const QBluetoothUuid kReplyUuid(QStringLiteral("6ac8bfea-67a3-4911-a4b9-e248c6b6ee18"));
const QString kPedalName = QStringLiteral("MacroPedal");

// A paired Controller is listed at once; one that is only advertising needs a
// little longer. The session's open timeout bounds the whole attempt.
const int kDiscoveryTimeoutMs = 10000;

// The default ATT MTU, when the platform doesn't say.
const int kDefaultMtu = 23;

bool isController(const QBluetoothDeviceInfo& info) {
  if (!(info.coreConfigurations() & QBluetoothDeviceInfo::LowEnergyCoreConfiguration))
    return false;
  // The scan response carries the service UUID; Windows' list of paired
  // devices may only carry the name.
  return info.serviceUuids().contains(kServiceUuid) || info.name() == kPedalName;
}

}  // namespace

BluetoothLink::BluetoothLink(QObject* parent) : ChunkedPedalLink(parent) {
  // Qt's Windows Bluetooth backend exists only in MSVC builds of Qt; MinGW
  // builds get a stub that supports no discovery at all.
  if (!(QBluetoothDeviceDiscoveryAgent::supportedDiscoveryMethods() &
        QBluetoothDeviceDiscoveryAgent::LowEnergyMethod)) {
    unavailableReason_ = tr("This build of the Configurator has no Bluetooth "
                            "support. Connect over USB instead.");
  } else if (QBluetoothLocalDevice::allDevices().isEmpty()) {
    unavailableReason_ = tr("This computer has no Bluetooth adapter. "
                            "Connect over USB instead.");
  }
}

BluetoothLink::~BluetoothLink() { tearDown(); }

QString BluetoothLink::controllerName() const {
  if (!found_.isValid()) return {};
  return QStringLiteral("%1 (%2)").arg(found_.name(), found_.address().toString());
}

void BluetoothLink::open() {
  if (state() != State::Closed) return;
  if (!available()) {
    emit errorOccurred(unavailableReason_);
    return;
  }
  setState(State::Opening);
  // Reconnect straight to the Controller found before; scan only the first time,
  // or after that failed.
  if (found_.isValid())
    connectTo(found_);
  else
    startDiscovery();
}

void BluetoothLink::close() {
  tearDown();
  setState(State::Closed);
}

int BluetoothLink::maxChunkSize() const {
  const int mtu = controller_ ? controller_->mtu() : -1;
  return (mtu > 0 ? mtu : kDefaultMtu) - 3;
}

void BluetoothLink::writeChunk(const QByteArray& chunk) {
  if (!service_ || !command_.isValid()) return;
  // With response: each write is acknowledged (characteristicWritten), which
  // paces the chunks so the Controller's buffer can't overrun.
  service_->writeCharacteristic(command_, chunk, QLowEnergyService::WriteWithResponse);
}

// --- Finding the Controller--------------------------------------------------

void BluetoothLink::startDiscovery() {
  discovery_ = new QBluetoothDeviceDiscoveryAgent(this);
  discovery_->setLowEnergyDiscoveryTimeout(kDiscoveryTimeoutMs);
  connect(discovery_, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered, this,
          &BluetoothLink::onDeviceDiscovered);
  connect(discovery_, &QBluetoothDeviceDiscoveryAgent::finished, this,
          &BluetoothLink::onDiscoveryFinished);
  connect(discovery_, &QBluetoothDeviceDiscoveryAgent::errorOccurred, this,
          [this] { fail(tr("Bluetooth search failed: %1").arg(discovery_->errorString())); });
  discovery_->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
}

void BluetoothLink::onDeviceDiscovered(const QBluetoothDeviceInfo& info) {
  if (!isController(info) || controller_) return;
  discovery_->stop();
  found_ = info;
  emit controllerChanged();
  connectTo(info);
}

void BluetoothLink::onDiscoveryFinished() {
  if (controller_ || state() != State::Opening) return;
  fail(tr("No MacroPedal found. Check that it is paired in Windows' Bluetooth "
          "settings, and press the Pedal to wake it."));
}

// --- Connecting ------------------------------------------------------------

void BluetoothLink::connectTo(const QBluetoothDeviceInfo& info) {
  controller_ = QLowEnergyController::createCentral(info, this);
  connect(controller_, &QLowEnergyController::connected, controller_,
          &QLowEnergyController::discoverServices);
  connect(controller_, &QLowEnergyController::discoveryFinished, this,
          &BluetoothLink::onServicesDiscovered);
  connect(controller_, &QLowEnergyController::errorOccurred, this,
          &BluetoothLink::onControllerError);
  connect(controller_, &QLowEnergyController::disconnected, this,
          &BluetoothLink::onDisconnected);
  controller_->connectToDevice();
}

void BluetoothLink::onServicesDiscovered() {
  if (!controller_->services().contains(kServiceUuid)) {
    fail(tr("This MacroPedal has no Bluetooth configuration service; update "
            "its firmware, or connect over USB."));
    return;
  }
  service_ = controller_->createServiceObject(kServiceUuid, this);
  if (!service_) {
    fail(tr("Could not open the Controller's configuration service."));
    return;
  }
  connect(service_, &QLowEnergyService::stateChanged, this,
          &BluetoothLink::onServiceStateChanged);
  connect(service_, &QLowEnergyService::errorOccurred, this, &BluetoothLink::onServiceError);
  connect(service_, &QLowEnergyService::descriptorWritten, this,
          &BluetoothLink::onDescriptorWritten);
  connect(service_, &QLowEnergyService::characteristicChanged, this,
          &BluetoothLink::onCharacteristicChanged);
  connect(service_, &QLowEnergyService::characteristicWritten, this,
          [this](const QLowEnergyCharacteristic& characteristic) {
            if (characteristic.uuid() == kCommandUuid) chunkWritten();
          });
  // The characteristics are not readable, so don't try.
  service_->discoverDetails(QLowEnergyService::SkipValueDiscovery);
}

void BluetoothLink::onServiceStateChanged(QLowEnergyService::ServiceState serviceState) {
  if (serviceState != QLowEnergyService::RemoteServiceDiscovered) return;
  command_ = service_->characteristic(kCommandUuid);
  reply_ = service_->characteristic(kReplyUuid);
  const QLowEnergyDescriptor subscription =
      reply_.isValid() ? reply_.clientCharacteristicConfiguration() : QLowEnergyDescriptor();
  if (!command_.isValid() || !subscription.isValid()) {
    fail(tr("The Controller's configuration service is not the one this "
            "Configurator knows; update the firmware or the Configurator."));
    return;
  }
  // Subscribe first: the Controller drops replies to an unsubscribed client.
  service_->writeDescriptor(subscription, QLowEnergyCharacteristic::CCCDEnableNotification);
}

void BluetoothLink::onDescriptorWritten(const QLowEnergyDescriptor& descriptor,
                                        const QByteArray& value) {
  if (state() != State::Opening ||
      descriptor.type() != QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration ||
      value != QLowEnergyCharacteristic::CCCDEnableNotification)
    return;
  setState(State::Open);
}

void BluetoothLink::onCharacteristicChanged(const QLowEnergyCharacteristic& characteristic,
                                            const QByteArray& value) {
  if (characteristic.uuid() == kReplyUuid) chunkReceived(value);
}

// --- Failures --------------------------------------------------------------

void BluetoothLink::onControllerError(QLowEnergyController::Error error) {
  if (error == QLowEnergyController::NoError || !controller_) return;
  // Next time, look for the Controller afresh (it may have been re-paired).
  found_ = QBluetoothDeviceInfo();
  emit controllerChanged();
  fail(tr("Bluetooth: %1").arg(controller_->errorString()));
}

void BluetoothLink::onServiceError(QLowEnergyService::ServiceError error) {
  switch (error) {
    case QLowEnergyService::NoError:
      return;
    case QLowEnergyService::DescriptorWriteError:
      fail(tr("The Controller refused the subscription. Pair it in Windows' "
              "Bluetooth settings first."));
      return;
    case QLowEnergyService::CharacteristicWriteError:
      fail(tr("A command could not be written to the Controller."));
      return;
    default:
      fail(tr("The Controller's configuration service failed (error %1).").arg(int(error)));
  }
}

void BluetoothLink::onDisconnected() {
  if (state() == State::Closed) return;
  emit errorOccurred(tr("the Bluetooth link dropped. On battery, the Controller "
                        "may have gone to Sleep, or it may be out of range."));
  close();
}

void BluetoothLink::fail(const QString& message) {
  if (state() == State::Closed) return;
  emit errorOccurred(message);
  close();
}

// Objects are deleted later: this often runs inside one of their signals.
void BluetoothLink::tearDown() {
  if (discovery_) {
    discovery_->disconnect(this);
    discovery_->stop();
    discovery_->deleteLater();
    discovery_ = nullptr;
  }
  if (service_) {
    service_->disconnect(this);
    service_->deleteLater();
    service_ = nullptr;
  }
  if (controller_) {
    controller_->disconnect(this);
    controller_->disconnectFromDevice();
    controller_->deleteLater();
    controller_ = nullptr;
  }
  command_ = QLowEnergyCharacteristic();
  reply_ = QLowEnergyCharacteristic();
}
