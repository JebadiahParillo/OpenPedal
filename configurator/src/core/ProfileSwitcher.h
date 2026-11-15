// The active-profile switching policy: follows the Foreground program and
// makes the Profile whose Game Match it is the Active Profile, or the Default
// Profile when none matches.
//
// - Focus must settle for kDebounceMs before anything is sent, so alt-tabbing
//   through windows writes nothing until it stops.
// - It only acts when the foreground program changes (or on connecting), so
//   a Profile Cycle on the Pedal holds until focus moves.
// - While the Pedal is disconnected or a save is running it waits, and
//   applies the latest foreground program once the session is Ready again.
// - The session never sends a SET ACTIVE for the Profile already active (or
//   already being activated).
#pragma once

#include <QObject>
#include <QString>

#include <memory>

#include "ForegroundProgram.h"
#include "PedalSession.h"
#include "SessionTimer.h"

class ProfileSwitcher : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString foregroundExecutable READ foregroundExecutable NOTIFY foregroundChanged)

 public:
  static constexpr int kDebounceMs = 500;

  // Waits on a real timer.
  ProfileSwitcher(PedalSession& session, ForegroundProgram& foreground,
                  QObject* parent = nullptr);
  // Waits on the given timer (tests run time by hand).
  ProfileSwitcher(PedalSession& session, ForegroundProgram& foreground,
                  SessionTimer& debounce, QObject* parent = nullptr);
  ~ProfileSwitcher() override;

  // The program in front, as last reported (for the status display).
  QString foregroundExecutable() const { return foreground_.executable(); }

 signals:
  void foregroundChanged();

 private:
  ProfileSwitcher(PedalSession& session, ForegroundProgram& foreground,
                  std::unique_ptr<SessionTimer> ownTimer, SessionTimer* timer,
                  QObject* parent);

  void onSessionStateChanged();
  void onFocusSettled();
  // Activates the foreground program's Profile if a switch is pending and the
  // session can take it now.
  void apply();

  PedalSession& session_;
  ForegroundProgram& foreground_;
  std::unique_ptr<SessionTimer> ownTimer_;
  SessionTimer& debounce_;
  bool switchPending_ = true;  // the foreground program's Profile is yet to be applied
};
