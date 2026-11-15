// The MacroPedal Configurator: wires the Bluetooth and USB serial Pedal
// links, the Configurator core and the Steam game library to the QML UI.
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QSettings>
#include <QVariantList>
#include <QVariantMap>

#include "BluetoothLink.h"
#include "GameLibrary.h"
#include "KeyNames.h"
#include "PedalConnection.h"
#include "PedalSession.h"
#include "SwitchablePedalLink.h"
#include "UsbSerialLink.h"

int main(int argc, char* argv[]) {
  QGuiApplication app(argc, argv);
  QGuiApplication::setOrganizationName(QStringLiteral("MacroPedal"));
  QGuiApplication::setApplicationName(QStringLiteral("Configurator"));
  // Fusion follows the system's light or dark palette consistently.
  QQuickStyle::setStyle(QStringLiteral("Fusion"));

  // Bluetooth, with USB serial as the fallback; the session talks through
  // whichever is chosen.
  BluetoothLink bluetoothLink;
  UsbSerialLink usbLink;
  SwitchablePedalLink link;
  PedalConnection connection(link, bluetoothLink, usbLink);
  PedalSession session(link);

  // Remember how the Controller was reached, and its serial port, between
  // runs. Without Bluetooth, USB it is.
  QSettings settings;
  usbLink.setPortName(settings.value(QStringLiteral("usb/port")).toString());
  QObject::connect(&usbLink, &UsbSerialLink::portNameChanged, &usbLink, [&] {
    settings.setValue(QStringLiteral("usb/port"), usbLink.portName());
  });
  const bool usb = !bluetoothLink.available() ||
                   settings.value(QStringLiteral("link/transport")).toString() ==
                       QLatin1String("usb");
  connection.setTransport(usb ? PedalConnection::Usb : PedalConnection::Bluetooth);
  QObject::connect(&connection, &PedalConnection::transportChanged, &connection, [&] {
    settings.setValue(QStringLiteral("link/transport"),
                      connection.transport() == PedalConnection::Usb
                          ? QStringLiteral("usb")
                          : QStringLiteral("bluetooth"));
  });

  GameLibrary gameLibrary;

  QVariantList keyChoices;
  for (const KeyName& key : shortcutKeys())
    keyChoices.append(QVariantMap{{QStringLiteral("name"), key.name},
                                  {QStringLiteral("usage"), int(key.usage)}});

  QQmlApplicationEngine engine;
  engine.setInitialProperties({
      {QStringLiteral("session"), QVariant::fromValue(&session)},
      {QStringLiteral("connection"), QVariant::fromValue(&connection)},
      {QStringLiteral("bluetoothLink"), QVariant::fromValue(&bluetoothLink)},
      {QStringLiteral("usbLink"), QVariant::fromValue(&usbLink)},
      {QStringLiteral("keyChoices"), keyChoices},
      {QStringLiteral("gameLibrary"), QVariant::fromValue(&gameLibrary)},
  });
  QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                   [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
  engine.loadFromModule("MacroPedal", "Main");
  return app.exec();
}
