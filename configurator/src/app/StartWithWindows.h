// Start with Windows: a per-user entry in the registry's Run key
// (HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run), which
// starts the Configurator in the tray at sign-in. Nothing machine-wide and
// no administrator rights.
#pragma once

#include <QObject>
#include <QString>

class StartWithWindows : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)

 public:
  static const QString kRunKey;
  static const QString kValueName;
  // The argument the Run entry passes: start in the tray, window hidden.
  static const QString kTrayArgument;

  // runKey and program are for tests; the app uses the defaults (the real
  // Run key and this executable).
  explicit StartWithWindows(QObject* parent = nullptr);
  StartWithWindows(const QString& runKey, const QString& program,
                   QObject* parent = nullptr);

  bool enabled() const;
  void setEnabled(bool enabled);

  // Points an existing entry at this executable, in case it has moved.
  void refresh();

  // The command line the Run entry holds.
  QString command() const;

 signals:
  void enabledChanged();

 private:
  QString runKey_;
  QString program_;
};
