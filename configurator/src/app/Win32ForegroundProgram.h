// The Foreground program port on Windows: polls which window is in front
// and names its process's executable.
//
// It stays a benign user-mode program (docs/adr/0001): it reads the
// foreground window's process ID, and finds that process's executable name
// in a Toolhelp process snapshot, so it never opens a handle to the game's
// process at all. No hooks, no injected input, nothing installed.
#pragma once

#include <QString>
#include <QTimer>

#include "ForegroundProgram.h"

class Win32ForegroundProgram : public ForegroundProgram {
  Q_OBJECT

 public:
  // How often the foreground window is checked. Checking is cheap: the
  // process is only looked up when the foreground process changes.
  static constexpr int kPollMs = 250;

  explicit Win32ForegroundProgram(QObject* parent = nullptr);

  QString executable() const override { return executable_; }

  // The executable file name of the process with this ID (e.g. "cs2.exe"),
  // from a process snapshot; empty if there is no such process.
  static QString executableOf(unsigned long processId);

 private:
  void poll();

  QTimer timer_;
  unsigned long processId_ = 0;
  QString executable_;
};
