// The MacroPedal Configurator: wires the USB serial Pedal link and the
// Configurator core to the QML UI.
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QSettings>
#include <QVariantList>
#include <QVariantMap>

#include "KeyNames.h"
#include "PedalSession.h"
#include "UsbSerialLink.h"

int main(int argc, char* argv[]) {
  QGuiApplication app(argc, argv);
  QGuiApplication::setOrganizationName(QStringLiteral("MacroPedal"));
  QGuiApplication::setApplicationName(QStringLiteral("Configurator"));
  // Fusion follows the system's light or dark palette consistently.
  QQuickStyle::setStyle(QStringLiteral("Fusion"));

  UsbSerialLink link;
  PedalSession session(link);

  // Remember the Controller's serial port between runs.
  QSettings settings;
  link.setPortName(settings.value(QStringLiteral("usb/port")).toString());
  QObject::connect(&link, &UsbSerialLink::portNameChanged, &link, [&] {
    settings.setValue(QStringLiteral("usb/port"), link.portName());
  });

  QVariantList keyChoices;
  for (const KeyName& key : shortcutKeys())
    keyChoices.append(QVariantMap{{QStringLiteral("name"), key.name},
                                  {QStringLiteral("usage"), int(key.usage)}});

  QQmlApplicationEngine engine;
  engine.setInitialProperties({
      {QStringLiteral("session"), QVariant::fromValue(&session)},
      {QStringLiteral("link"), QVariant::fromValue(&link)},
      {QStringLiteral("keyChoices"), keyChoices},
  });
  QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                   [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
  engine.loadFromModule("MacroPedal", "Main");
  return app.exec();
}
