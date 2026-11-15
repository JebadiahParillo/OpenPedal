#include "StartWithWindows.h"

#include <QCoreApplication>
#include <QDir>
#include <QSettings>

const QString StartWithWindows::kRunKey = QStringLiteral(
    "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run");
const QString StartWithWindows::kValueName = QStringLiteral("MacroPedal Configurator");
const QString StartWithWindows::kTrayArgument = QStringLiteral("--tray");

StartWithWindows::StartWithWindows(QObject* parent)
    : StartWithWindows(kRunKey, QCoreApplication::applicationFilePath(), parent) {}

StartWithWindows::StartWithWindows(const QString& runKey, const QString& program,
                                   QObject* parent)
    : QObject(parent), runKey_(runKey), program_(program) {}

bool StartWithWindows::enabled() const {
  return QSettings(runKey_, QSettings::NativeFormat).contains(kValueName);
}

void StartWithWindows::setEnabled(bool enabled) {
  if (enabled == this->enabled()) return;
  QSettings run(runKey_, QSettings::NativeFormat);
  if (enabled)
    run.setValue(kValueName, command());
  else
    run.remove(kValueName);
  run.sync();
  emit enabledChanged();
}

void StartWithWindows::refresh() {
  if (!enabled()) return;
  QSettings run(runKey_, QSettings::NativeFormat);
  if (run.value(kValueName).toString() != command()) run.setValue(kValueName, command());
}

QString StartWithWindows::command() const {
  return QLatin1Char('"') + QDir::toNativeSeparators(program_) + QStringLiteral("\" ") +
         kTrayArgument;
}
