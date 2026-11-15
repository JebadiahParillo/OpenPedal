// The Foreground program port: which program the user is looking at. The
// Win32 adapter watches the foreground window; tests script it. The
// Configurator core only ever learns the program's executable name.
#pragma once

#include <QObject>
#include <QString>

class ForegroundProgram : public QObject {
  Q_OBJECT

 public:
  using QObject::QObject;

  // The foreground program's executable file name (e.g. "cs2.exe"), or
  // empty while it is unknown.
  virtual QString executable() const = 0;

 signals:
  // A different program came to the foreground.
  void changed();
};
