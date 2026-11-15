#include "ProfileSwitcher.h"

#include "GameMatch.h"

ProfileSwitcher::ProfileSwitcher(PedalSession& session, ForegroundProgram& foreground,
                                 QObject* parent)
    : ProfileSwitcher(session, foreground, std::make_unique<QtSessionTimer>(), nullptr,
                      parent) {}

ProfileSwitcher::ProfileSwitcher(PedalSession& session, ForegroundProgram& foreground,
                                 SessionTimer& debounce, QObject* parent)
    : ProfileSwitcher(session, foreground, nullptr, &debounce, parent) {}

ProfileSwitcher::ProfileSwitcher(PedalSession& session, ForegroundProgram& foreground,
                                 std::unique_ptr<SessionTimer> ownTimer,
                                 SessionTimer* timer, QObject* parent)
    : QObject(parent),
      session_(session),
      foreground_(foreground),
      ownTimer_(std::move(ownTimer)),
      debounce_(timer ? *timer : *ownTimer_) {
  connect(&foreground_, &ForegroundProgram::changed, this, [this] {
    debounce_.start(kDebounceMs);
    emit foregroundChanged();
  });
  connect(&debounce_, &SessionTimer::expired, this, &ProfileSwitcher::onFocusSettled);
  connect(&session_, &PedalSession::stateChanged, this,
          &ProfileSwitcher::onSessionStateChanged);
}

ProfileSwitcher::~ProfileSwitcher() = default;

void ProfileSwitcher::onFocusSettled() {
  switchPending_ = true;
  apply();
}

void ProfileSwitcher::onSessionStateChanged() {
  // Whatever the Controller did while it was away, the next connection
  // matches it to the program in front again.
  if (session_.state() == PedalSession::State::Disconnected) switchPending_ = true;
  apply();
}

void ProfileSwitcher::apply() {
  if (!switchPending_ || session_.state() != PedalSession::State::Ready) return;
  switchPending_ = false;
  const QString executable = foreground_.executable();
  if (executable.isEmpty()) return;  // unknown: leave the Active Profile alone
  session_.setActiveProfile(resolveProfile(session_.controllerConfig(), executable));
}
