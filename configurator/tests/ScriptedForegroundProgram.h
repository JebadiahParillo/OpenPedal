// A scripted Foreground program: the test brings programs to the front.
#pragma once

#include "ForegroundProgram.h"

class ScriptedForegroundProgram : public ForegroundProgram {
  Q_OBJECT

 public:
  using ForegroundProgram::ForegroundProgram;

  QString executable() const override { return executable_; }

  // The program with this executable comes to the foreground.
  void bringToFront(const QString& executable) {
    if (executable == executable_) return;
    executable_ = executable;
    emit changed();
  }

 private:
  QString executable_;
};
