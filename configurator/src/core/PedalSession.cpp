#include "PedalSession.h"

#include <algorithm>

#include "Base64.h"
#include "KeyNames.h"
#include "Version.h"

using namespace macropedal;

namespace {

// The value of "key=value" in a space-separated reply, or "" if absent.
QByteArray field(const QByteArray& reply, const QByteArray& key) {
  const QByteArray prefix = key + '=';
  for (const QByteArray& part : reply.split(' '))
    if (part.startsWith(prefix)) return part.mid(prefix.size());
  return {};
}

// "ERR <CODE> <message>": the code, or "" for a reply that isn't an error.
QByteArray errorCode(const QByteArray& reply) {
  if (!reply.startsWith("ERR ")) return {};
  return reply.mid(4).split(' ').value(0);
}

// Two configurations are the same apart from which Profile is active.
bool sameApartFromActiveProfile(Config a, const Config& b) {
  a.activeProfile = b.activeProfile;
  return a == b;
}

// The human-readable part of a reply: an error's message, else the reply.
QString errorMessage(const QByteArray& reply) {
  if (!reply.startsWith("ERR ")) return QString::fromUtf8(reply);
  const qsizetype space = reply.indexOf(' ', 4);
  return space < 0 ? QString::fromUtf8(errorCode(reply))
                   : QString::fromUtf8(reply.mid(space + 1));
}

}  // namespace

PedalSession::PedalSession(PedalLink& link, QObject* parent)
    : PedalSession(link, std::make_unique<QtSessionTimer>(), nullptr, parent) {}

PedalSession::PedalSession(PedalLink& link, SessionTimer& timer, QObject* parent)
    : PedalSession(link, nullptr, &timer, parent) {}

PedalSession::PedalSession(PedalLink& link, std::unique_ptr<SessionTimer> ownTimer,
                           SessionTimer* timer, QObject* parent)
    : QObject(parent),
      link_(link),
      ownTimer_(std::move(ownTimer)),
      timer_(timer ? *timer : *ownTimer_) {
  connect(&link_, &PedalLink::stateChanged, this, &PedalSession::onLinkStateChanged);
  connect(&link_, &PedalLink::lineReceived, this, &PedalSession::onLine);
  connect(&link_, &PedalLink::errorOccurred, this, &PedalSession::onLinkError);
  connect(&link_, &PedalLink::transferProgress, this, &PedalSession::onTransferProgress);
  connect(&timer_, &SessionTimer::expired, this, &PedalSession::onTimerExpired);
}

PedalSession::~PedalSession() = default;

QStringList PedalSession::profileNames() const {
  QStringList names;
  for (const Profile& profile : config_.profiles)
    names.append(QString::fromStdString(profile.name));
  return names;
}

int PedalSession::activeProfile() const {
  return loaded_ ? config_.activeProfile : -1;
}

void PedalSession::connectToPedal() {
  if (state_ != State::Disconnected) return;
  setError({});
  setState(State::Connecting);
  timer_.start(kOpenTimeoutMs);
  link_.open();
  // A link that could not even start opening stays closed.
  if (link_.state() == PedalLink::State::Closed) linkLost();
}

void PedalSession::disconnectFromPedal() {
  closing_ = true;
  link_.close();
  closing_ = false;
  linkLost();  // in case the link was already closed
}

void PedalSession::reload() {
  if (state_ != State::Ready) return;
  setError({});
  unsaved_ = false;
  readConfig();
}

// The document carries the Active Profile too, so a save first asks which
// one the Controller is using now (a Profile Cycle may have changed it since
// the read), and keeps it.
void PedalSession::save() {
  if (state_ != State::Ready) return;
  setError({});
  setState(State::Saving);
  send("STATUS", [this](const QByteArray& reply) { onStatusBeforeSave(reply); });
}

void PedalSession::onStatusBeforeSave(const QByteArray& reply) {
  if (!applyStatus(reply)) {
    setError(tr("Could not save: the Controller answered the status check "
                "with: %1").arg(errorMessage(reply)));
    setState(State::Ready);
    return;
  }
  const std::vector<uint8_t> bytes = encodeConfig(config_);
  send("PUT CONFIG " +
           QByteArray::fromStdString(base64Encode(bytes.data(), bytes.size())),
       [this](const QByteArray& reply) { onSaved(reply); });
}

void PedalSession::refreshStatus() {
  if (state_ != State::Ready || awaitingReply_) return;
  send("STATUS", [this](const QByteArray& reply) { onStatus(reply); });
}

void PedalSession::onStatus(const QByteArray& reply) { applyStatus(reply); }

bool PedalSession::setActiveProfile(int profile) {
  if (state_ != State::Ready || profile < 0 ||
      profile >= static_cast<int>(read_.profiles.size()))
    return false;
  const int current = activating_ >= 0 ? activating_ : config_.activeProfile;
  if (profile == current) return true;
  activating_ = profile;
  ++activationsInFlight_;
  send("SET ACTIVE " + QByteArray::number(profile),
       [this, profile](const QByteArray& reply) { onActivated(profile, reply); });
  return true;
}

void PedalSession::onActivated(int profile, const QByteArray& reply) {
  // Until the last one queued has answered, it is what will be active.
  if (--activationsInFlight_ == 0) activating_ = -1;
  // ERR STORAGE: in use until the next power cut; the next switch stores it.
  if (reply != "OK" && errorCode(reply) != "STORAGE") {
    setError(tr("The Controller refused to switch Profile: %1").arg(errorMessage(reply)));
    return;
  }
  if (profile == config_.activeProfile) return;
  config_.activeProfile = static_cast<uint8_t>(profile);
  read_.activeProfile = config_.activeProfile;
  emit configChanged();
}

bool PedalSession::applyStatus(const QByteArray& reply) {
  bool ok = false;
  const int active = field(reply, "active").toInt(&ok);
  if (!reply.startsWith("OK STATUS ") || !ok || active < 0 ||
      active >= static_cast<int>(config_.profiles.size()))
    return false;
  // The Active Profile is the Controller's to choose (a Profile Cycle may
  // have changed it); following it is not an edit.
  if (active != config_.activeProfile) {
    config_.activeProfile = static_cast<uint8_t>(active);
    read_.activeProfile = config_.activeProfile;
    emit configChanged();
  }
  const int battery = field(reply, "battery").toInt(&ok);
  const QByteArray firmware = field(reply, "firmware");
  setStatus(firmware.isEmpty() ? firmwareVersion_ : QString::fromUtf8(firmware),
            ok && battery >= 0 && battery <= 100 ? battery : -1);
  return true;
}

// --- Commands --------------------------------------------------------------

void PedalSession::send(const QByteArray& line, ReplyHandler onReply) {
  queue_.enqueue({line, std::move(onReply)});
  sendNext();
}

// One command is in flight at a time: each gets exactly one reply line.
void PedalSession::sendNext() {
  if (awaitingReply_ || queue_.isEmpty()) return;
  awaitingReply_ = true;
  timer_.start(kReplyTimeoutMs);
  link_.sendLine(queue_.head().line);
}

void PedalSession::onLine(const QByteArray& line) {
  if (line.startsWith('#')) return;  // a diagnostic, not a reply
  if (!awaitingReply_) return;       // nothing asked for it
  const Command command = queue_.dequeue();
  awaitingReply_ = false;
  timer_.stop();
  command.onReply(line);
  sendNext();
}

void PedalSession::onLinkStateChanged(PedalLink::State state) {
  if (state == PedalLink::State::Open && state_ == State::Connecting) {
    linkError_.clear();
    send("VERSION", [this](const QByteArray& reply) { onVersion(reply); });
  } else if (state == PedalLink::State::Closed) {
    linkLost();
  }
}

void PedalSession::onLinkError(const QString& message) { linkError_ = message; }

// A slow link is still moving the command or its reply: the wait starts over.
void PedalSession::onTransferProgress() {
  if (awaitingReply_) timer_.start(kReplyTimeoutMs);
}

// The link took too long to open, or the Controller to answer. Either way
// it is not coming back by itself; giving up keeps the app responsive.
void PedalSession::onTimerExpired() {
  if (state_ == State::Disconnected) return;
  if (awaitingReply_) {
    fail(tr("The Controller did not answer, so the Configurator disconnected. "
            "On battery, it may have gone to Sleep."));
  } else {
    fail(tr("Could not reach the Controller. On battery, it may be asleep: "
            "press the Pedal to wake it, then connect again. It may also be "
            "out of range."));
  }
}

void PedalSession::linkLost() {
  queue_.clear();
  awaitingReply_ = false;
  activating_ = -1;
  activationsInFlight_ = 0;
  timer_.stop();
  setStatus({}, -1);
  const State was = state_;
  setState(State::Disconnected);
  if (closing_ || was == State::Disconnected) return;
  if (was == State::Connecting) {
    setError(linkError_.isEmpty()
                 ? tr("Could not connect to the Controller.")
                 : tr("Could not connect to the Controller: %1").arg(linkError_));
  } else {
    setError(linkError_.isEmpty()
                 ? tr("The Controller disconnected.")
                 : tr("Lost the Controller: %1").arg(linkError_));
  }
}

void PedalSession::fail(const QString& error) {
  disconnectFromPedal();
  setError(error);
}

void PedalSession::onVersion(const QByteArray& reply) {
  if (!reply.startsWith("OK VERSION ")) {
    fail(tr("This doesn't answer like a MacroPedal Controller (%1).")
             .arg(errorMessage(reply)));
    return;
  }
  const QByteArray protocol = field(reply, "protocol");
  const QString firmware = QString::fromUtf8(field(reply, "firmware"));
  if (protocol != QByteArray::number(macropedal::kProtocolVersion)) {
    const QString warning =
        tr("The Controller (firmware %1) speaks protocol %2, but this "
           "Configurator speaks protocol %3. Update the one that is older.")
            .arg(firmware.isEmpty() ? tr("unknown") : firmware,
                 QString::fromUtf8(protocol))
            .arg(macropedal::kProtocolVersion);
    // Shown by the status as the warning, not repeated as an error.
    disconnectFromPedal();
    setProtocolWarning(warning);
    return;
  }
  setProtocolWarning({});
  setStatus(firmware, -1);
  setError({});
  readConfig();
}

void PedalSession::readConfig() {
  setState(State::Reading);
  send("GET CONFIG", [this](const QByteArray& reply) { onConfig(reply); });
}

void PedalSession::onConfig(const QByteArray& reply) {
  const QByteArray prefix = "OK CONFIG ";
  if (!reply.startsWith(prefix)) {
    fail(tr("Could not read the configuration: %1").arg(errorMessage(reply)));
    return;
  }
  std::vector<uint8_t> bytes;
  Config config;
  ConfigError invalid;
  if (!base64Decode(reply.mid(prefix.size()).toStdString(), bytes)) {
    fail(tr("The Controller sent a configuration that is not valid base64."));
    return;
  }
  if (!decodeConfig(bytes.data(), bytes.size(), config, &invalid)) {
    fail(tr("The Controller sent a configuration this Configurator can't use: %1")
             .arg(QString::fromStdString(invalid.message)));
    return;
  }
  // Unsaved edits (say, from before the link dropped) are kept only if the
  // Controller still holds the configuration they were made to.
  if (unsaved_ && sameApartFromActiveProfile(config, read_)) {
    config_.activeProfile = config.activeProfile;
  } else {
    if (unsaved_) {
      setError(tr("The Controller's configuration changed while it was "
                  "disconnected, so your unsaved changes were discarded."));
    }
    config_ = config;
    unsaved_ = false;
  }
  read_ = config;
  loaded_ = true;
  emit configChanged();
  // The battery level comes with the status; a Controller that can't give
  // it can still be edited.
  send("STATUS", [this](const QByteArray& reply) { onStatusAfterRead(reply); });
}

void PedalSession::onStatusAfterRead(const QByteArray& reply) {
  applyStatus(reply);
  setState(State::Ready);
}

void PedalSession::onSaved(const QByteArray& reply) {
  const bool inUse = reply == "OK" || errorCode(reply) == "STORAGE";
  if (!inUse) {
    setError(tr("The Controller refused the change: %1").arg(errorMessage(reply)));
    setState(State::Ready);
    return;
  }
  if (reply != "OK") {
    setError(tr("The Controller is using the change but could not store it, "
                "so it will be lost at the next power cut."));
  }
  read_ = config_;
  unsaved_ = false;
  emit configChanged();
  setState(State::Ready);
  emit saved();
}

// --- Tap Shortcut ----------------------------------------------------------

bool PedalSession::tapIsShortcut(int profile) const {
  const Profile* p = profileAt(profile);
  return p && p->actions[kTap].type == Action::kShortcut;
}

int PedalSession::tapModifiers(int profile) const {
  if (!tapIsShortcut(profile)) return 0;
  return leftHandModifiers(profileAt(profile)->actions[kTap].shortcut.modifiers);
}

int PedalSession::tapKey(int profile) const {
  if (!tapIsShortcut(profile)) return 0;
  return profileAt(profile)->actions[kTap].shortcut.key;
}

QString PedalSession::tapDescription(int profile) const {
  const Profile* p = profileAt(profile);
  if (!p) return {};
  const Action& tap = p->actions[kTap];
  switch (tap.type) {
    case Action::kShortcut:
      return describeShortcut(tap.shortcut.modifiers, tap.shortcut.key);
    case Action::kSequence: return tr("A Sequence");
    case Action::kHold: return tr("A Hold");
    case Action::kMediaKey: return tr("A Media Key");
    case Action::kNone: break;
  }
  return tr("Nothing");
}

bool PedalSession::setTapShortcut(int profile, int modifiers, int key) {
  if (!profileAt(profile)) return false;
  if (key <= 0 || key > 0xFF) {
    setError(tr("A Shortcut needs one key."));
    return false;
  }
  if (modifiers < 0 || modifiers > (Ctrl | Shift | Alt | Win)) return false;
  Config candidate = config_;
  Action& tap = candidate.profiles[profile].actions[kTap];
  // A modifier that stays held keeps its side (e.g. Right Ctrl).
  const uint8_t before = tapIsShortcut(profile) ? tap.shortcut.modifiers : 0;
  tap = Action();
  tap.type = Action::kShortcut;
  tap.shortcut.modifiers = keepModifierSides(before, static_cast<uint8_t>(modifiers));
  tap.shortcut.key = static_cast<uint8_t>(key);
  return applyEdit(candidate);
}

// --- Game Match ------------------------------------------------------------

QString PedalSession::gameMatch(int profile) const {
  const Profile* p = profileAt(profile);
  return p ? QString::fromStdString(p->gameMatch) : QString();
}

bool PedalSession::setGameMatch(int profile, const QString& executable) {
  if (!profileAt(profile)) return false;
  QString name = executable.trimmed();
  const qsizetype folder =
      std::max(name.lastIndexOf(QLatin1Char('/')), name.lastIndexOf(QLatin1Char('\\')));
  name = name.mid(folder + 1);
  Config candidate = config_;
  candidate.profiles[profile].gameMatch = name.toStdString();
  return applyEdit(candidate);
}

bool PedalSession::applyEdit(const Config& candidate) {
  // The Controller's own rules, so it is never sent a document it would
  // reject.
  ConfigError rejected;
  if (!validateConfig(candidate, &rejected)) {
    setError(QString::fromStdString(rejected.message));
    return false;
  }
  setError({});
  if (candidate == config_) return true;
  config_ = candidate;
  unsaved_ = true;
  emit configChanged();
  return true;
}

// --- Helpers ---------------------------------------------------------------

void PedalSession::setState(State state) {
  if (state == state_) return;
  state_ = state;
  emit stateChanged();
}

void PedalSession::setStatus(const QString& firmwareVersion, int battery) {
  if (firmwareVersion == firmwareVersion_ && battery == battery_) return;
  firmwareVersion_ = firmwareVersion;
  battery_ = battery;
  emit statusChanged();
}

void PedalSession::setProtocolWarning(const QString& warning) {
  if (warning == protocolWarning_) return;
  protocolWarning_ = warning;
  emit statusChanged();
}

void PedalSession::setError(const QString& error) {
  if (error == error_) return;
  error_ = error;
  emit errorChanged();
}

const Profile* PedalSession::profileAt(int profile) const {
  if (profile < 0 || profile >= static_cast<int>(config_.profiles.size()))
    return nullptr;
  return &config_.profiles[profile];
}
