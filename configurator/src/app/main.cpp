// The MacroPedal Configurator: wires the Bluetooth and USB serial Pedal
// links, the Configurator core, the foreground watcher, the tray and the
// Steam game library to the QML UI.
//
// It lives in the system tray: closing the window leaves it running and
// switching Profiles; "--tray" (as Start with Windows passes) starts it with
// the window hidden. Only one runs at a time; starting it again opens the
// running one's window.
#include <QApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSettings>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "AutoConnect.h"
#include "BluetoothLink.h"
#include "GameLibrary.h"
#include "KeyNames.h"
#include "LowBatteryAlert.h"
#include "PedalConnection.h"
#include "PedalSession.h"
#include "ProfileSwitcher.h"
#include "StartWithWindows.h"
#include "SwitchablePedalLink.h"
#include "TrayIcon.h"
#include "UsbSerialLink.h"
#include "Win32ForegroundProgram.h"

namespace {

// How often the battery and Active Profile are read. Each STATUS briefly
// turns off the Controller's power-saving slave latency, so not too often.
constexpr int kStatusPollMs = 5 * 60 * 1000;

QString instanceName() {
  return QStringLiteral("MacroPedalConfigurator-") + qEnvironmentVariable("USERNAME");
}

// Asks a Configurator that is already running to show its window. True if
// one answered.
bool showRunningInstance() {
  QLocalSocket socket;
  socket.connectToServer(instanceName());
  if (!socket.waitForConnected(500)) return false;
  socket.write("show\n");
  socket.waitForBytesWritten(500);
  return true;
}

}  // namespace

int main(int argc, char* argv[]) {
  QApplication app(argc, argv);
  QApplication::setOrganizationName(QStringLiteral("MacroPedal"));
  QApplication::setApplicationName(QStringLiteral("Configurator"));
  QApplication::setApplicationVersion(QStringLiteral(MACROPEDAL_VERSION));
  QApplication::setQuitOnLastWindowClosed(false);  // the tray keeps it running
  // Fusion follows the system's light or dark palette consistently.
  QQuickStyle::setStyle(QStringLiteral("Fusion"));

  if (showRunningInstance()) return 0;
  QLocalServer instance;
  instance.listen(instanceName());

  const bool startInTray = app.arguments().contains(StartWithWindows::kTrayArgument);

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

  // Stay connected once a connection has worked, so switching keeps going
  // from the tray (and after the Pedal wakes from Sleep).
  QtSessionTimer retryTimer;
  AutoConnect autoConnect(session, retryTimer,
                          settings.value(QStringLiteral("link/autoConnect")).toBool());
  QObject::connect(&autoConnect, &AutoConnect::enabledChanged, &autoConnect, [&] {
    settings.setValue(QStringLiteral("link/autoConnect"), autoConnect.enabled());
  });

  // Follow the battery and the Active Profile (a Profile Cycle changes it).
  QTimer statusPoll;
  QObject::connect(&statusPoll, &QTimer::timeout, &session, &PedalSession::refreshStatus);
  statusPoll.start(kStatusPollMs);

  // Automatic switching: the Profile for the program in front.
  Win32ForegroundProgram foreground;
  ProfileSwitcher switcher(session, foreground);

  // The tray, the low-battery warning and Start with Windows.
  StartWithWindows autostart;
  autostart.refresh();
  LowBatteryAlert lowBattery(session);
  TrayIcon tray(session, lowBattery, autostart);

  GameLibrary gameLibrary;

  QVariantList keyChoices;
  for (const KeyName& key : shortcutKeys())
    keyChoices.append(QVariantMap{{QStringLiteral("name"), key.name},
                                  {QStringLiteral("usage"), int(key.usage)}});

  QQmlApplicationEngine engine;
  engine.setInitialProperties({
      {QStringLiteral("visible"), !startInTray},
      {QStringLiteral("session"), QVariant::fromValue(&session)},
      {QStringLiteral("connection"), QVariant::fromValue(&connection)},
      {QStringLiteral("autoConnect"), QVariant::fromValue(&autoConnect)},
      {QStringLiteral("switcher"), QVariant::fromValue(&switcher)},
      {QStringLiteral("bluetoothLink"), QVariant::fromValue(&bluetoothLink)},
      {QStringLiteral("usbLink"), QVariant::fromValue(&usbLink)},
      {QStringLiteral("keyChoices"), keyChoices},
      {QStringLiteral("gameLibrary"), QVariant::fromValue(&gameLibrary)},
      {QStringLiteral("autostart"), QVariant::fromValue(&autostart)},
  });
  QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                   [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
  engine.loadFromModule("MacroPedal", "Main");
  if (engine.rootObjects().isEmpty()) return 1;
  tray.setWindow(qobject_cast<QQuickWindow*>(engine.rootObjects().constFirst()));

  // Starting the Configurator again shows this one's window.
  QObject::connect(&instance, &QLocalServer::newConnection, &tray, [&] {
    while (QLocalSocket* socket = instance.nextPendingConnection()) {
      QObject::connect(socket, &QLocalSocket::disconnected, socket,
                       &QObject::deleteLater);
      tray.showWindow();
    }
  });

  autoConnect.start();
  return app.exec();
}
