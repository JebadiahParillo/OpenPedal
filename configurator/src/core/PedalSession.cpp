#include "PedalSession.h"

#include <algorithm>

#include "ActionMaps.h"
#include "Base64.h"
#include "GestureRecognizer.h"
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
  for (const Profile& profile : edits_.config.profiles)
    names.append(QString::fromStdString(profile.name));
  return names;
}

int PedalSession::activeProfile() const {
  return loaded_ ? edits_.config.activeProfile : -1;
}

void PedalSession::connectToPedal() {
  if (state_ != State::Disconnected) return;
  setError({});
  droppedAfterForget_ = false;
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
  const std::vector<uint8_t> bytes = encodeConfig(edits_.config);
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
  const int current = activating_ >= 0 ? activating_ : read_.activeProfile;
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
  followControllerActiveProfile(profile);
}

// The Controller numbers Profiles in its own order; unsaved edits may have
// moved them, so the Active Profile follows the Profile, not its place.
void PedalSession::followControllerActiveProfile(int active) {
  const int edited = edits_.editedIndexOf(active);
  const bool changed = active != read_.activeProfile ||
                       (edited >= 0 && edited != edits_.config.activeProfile);
  read_.activeProfile = static_cast<uint8_t>(active);
  // A Profile removed by unsaved edits leaves the edited Active Profile be.
  if (edited >= 0) edits_.config.activeProfile = static_cast<uint8_t>(edited);
  if (changed) emit configChanged();
}

bool PedalSession::applyStatus(const QByteArray& reply) {
  bool ok = false;
  const int active = field(reply, "active").toInt(&ok);
  if (!reply.startsWith("OK STATUS ") || !ok || active < 0 ||
      active >= static_cast<int>(read_.profiles.size()))
    return false;
  // The Active Profile is the Controller's to choose (a Profile Cycle may
  // have changed it); following it is not an edit.
  followControllerActiveProfile(active);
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
  forgetDropExpected_ = false;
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
  if (was != State::Disconnected) droppedAfterForget_ = forgetDropExpected_ && !closing_;
  forgetDropExpected_ = false;
  setState(State::Disconnected);
  if (closing_ || droppedAfterForget_ || was == State::Disconnected) return;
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
    followControllerActiveProfile(config.activeProfile);
  } else {
    if (unsaved_) {
      setError(tr("The Controller's configuration changed while it was "
                  "disconnected, so your unsaved changes were discarded."));
    }
    edits_ = EditedProfiles::asRead(config);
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
  edits_ = EditedProfiles::asRead(edits_.config);
  read_ = edits_.config;
  unsaved_ = false;
  emit configChanged();
  setState(State::Ready);
  emit saved();
}

// --- Actions ---------------------------------------------------------------

QVariantMap PedalSession::action(int profile, int gesture) const {
  const Action* bound = actionAt(profile, gesture);
  return bound ? actionToMap(*bound) : QVariantMap();
}

bool PedalSession::setAction(int profile, int gesture, const QVariantMap& action) {
  if (!actionAt(profile, gesture)) return false;
  Action built;
  QString malformed;
  if (!actionFromMap(action, built, malformed)) {
    setError(malformed);
    return false;
  }
  return editProfile(profile, [&](Profile& p) { p.actions[gesture] = built; });
}

QString PedalSession::actionDescription(int profile, int gesture) const {
  const Action* bound = actionAt(profile, gesture);
  return bound ? describeAction(*bound) : QString();
}

bool PedalSession::setTapShortcut(int profile, int modifiers, int key) {
  QVariantMap tap = action(profile, Tap);
  // A modifier that stays held keeps its side (e.g. Right Ctrl).
  if (tap.value(QStringLiteral("type")).toInt() != ShortcutAction)
    tap.insert(QStringLiteral("sides"), 0);
  tap.insert(QStringLiteral("type"), ShortcutAction);
  tap.insert(QStringLiteral("modifiers"), modifiers);
  tap.insert(QStringLiteral("key"), key);
  return setAction(profile, Tap, tap);
}

// --- Profile fields --------------------------------------------------------

bool PedalSession::renameProfile(int profile, const QString& name) {
  if (!profileAt(profile)) return false;
  const QString trimmed = name.trimmed();
  if (trimmed.isEmpty()) {
    setError(tr("A Profile needs a name."));
    return false;
  }
  return editProfile(profile, [&](Profile& p) { p.name = trimmed.toStdString(); });
}

bool PedalSession::competitive(int profile) const {
  const Profile* p = profileAt(profile);
  return p && p->competitive;
}

bool PedalSession::setCompetitive(int profile, bool competitive) {
  return editProfile(profile, [&](Profile& p) { p.competitive = competitive; });
}

bool PedalSession::pauseVariation(int profile) const {
  const Profile* p = profileAt(profile);
  return p && p->pauseVariation;
}

bool PedalSession::setPauseVariation(int profile, bool vary) {
  return editProfile(profile, [&](Profile& p) { p.pauseVariation = vary; });
}

int PedalSession::multiPressWindow(int profile) const {
  const Profile* p = profileAt(profile);
  return p ? p->multiPressWindowMs : 0;
}

bool PedalSession::setMultiPressWindow(int profile, int ms) {
  if (!profileAt(profile)) return false;
  if (ms < 0 || ms > 0xFFFF) {
    setError(tr("The Multi-press Window can be at most 65535 ms."));
    return false;
  }
  return editProfile(profile, [&](Profile& p) {
    p.multiPressWindowMs = static_cast<uint16_t>(ms);
  });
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
  return editProfile(profile, [&](Profile& p) { p.gameMatch = name.toStdString(); });
}

// --- The Profile list ------------------------------------------------------

int PedalSession::addProfile() {
  if (!loaded_) return -1;
  Profile added;
  added.name = tr("New Profile").toStdString();
  EditedProfiles candidate = edits_;
  const int index = static_cast<int>(candidate.config.profiles.size());
  candidate.insert(index, added);
  return applyEdit(candidate) ? index : -1;
}

int PedalSession::duplicateProfile(int profile) {
  const Profile* original = profileAt(profile);
  if (!original) return -1;
  Profile copy = *original;
  copy.name = tr("%1 copy").arg(QString::fromStdString(original->name)).toStdString();
  // Two Profiles for one game: switching would only ever pick the first.
  copy.gameMatch.clear();
  EditedProfiles candidate = edits_;
  candidate.insert(profile + 1, copy);
  return applyEdit(candidate) ? profile + 1 : -1;
}

bool PedalSession::removeProfile(int profile) {
  if (!profileAt(profile)) return false;
  EditedProfiles candidate = edits_;
  candidate.remove(profile);
  return applyEdit(candidate);
}

bool PedalSession::moveProfile(int from, int to) {
  if (!profileAt(from) || !profileAt(to)) return false;
  EditedProfiles candidate = edits_;
  candidate.move(from, to);
  return applyEdit(candidate);
}

int PedalSession::defaultProfile() const {
  return loaded_ ? edits_.config.settings.defaultProfile : -1;
}

// --- Settings --------------------------------------------------------------

int PedalSession::idleTimeoutSeconds() const {
  return loaded_ ? static_cast<int>(edits_.config.settings.idleTimeoutMs / 1000u) : -1;
}

bool PedalSession::setIdleTimeoutSeconds(int seconds) {
  if (!loaded_) return false;
  if (seconds < 0 || seconds > maxIdleTimeoutSeconds()) {
    setError(tr("The Idle Timeout must be between 0 (never Sleep) and %1 "
                "seconds.").arg(maxIdleTimeoutSeconds()));
    return false;
  }
  return editSettings([&](Settings& settings) {
    settings.idleTimeoutMs = static_cast<uint32_t>(seconds) * 1000u;
  });
}

bool PedalSession::profileCycleEnabled() const {
  return loaded_ && edits_.config.settings.profileCycleEnabled;
}

bool PedalSession::setProfileCycleEnabled(bool enabled) {
  return editSettings([&](Settings& settings) { settings.profileCycleEnabled = enabled; });
}

bool PedalSession::setDefaultProfile(int profile) {
  // Out of range is left for the Controller's own check to refuse; a
  // negative index would wrap into range as a byte.
  const int stored = profile < 0 ? 0xFF : std::min(profile, 0xFF);
  return editSettings([&](Settings& settings) {
    settings.defaultProfile = static_cast<uint8_t>(stored);
  });
}

// --- Pairing ---------------------------------------------------------------

bool PedalSession::forgetPairing() {
  if (state_ != State::Ready) return false;
  setError({});
  send("FORGET", [this](const QByteArray& reply) { onForgotten(reply); });
  return true;
}

void PedalSession::onForgotten(const QByteArray& reply) {
  if (reply != "OK") {
    setError(tr("The Controller did not forget its pairings: %1").arg(errorMessage(reply)));
    return;
  }
  // Over Bluetooth the Controller now drops this link, whose pairing it has
  // just deleted.
  forgetDropExpected_ = true;
  emit pairingForgotten();
}

QVariantList PedalSession::mediaKeyChoices() {
  QVariantList choices;
  for (const MediaKeyName& key : mediaKeys())
    choices.append(QVariantMap{{QStringLiteral("usage"), key.usage},
                               {QStringLiteral("name"), key.name}});
  return choices;
}

QString PedalSession::competitiveWarning() {
  return tr("Some games ban one press doing several things: CS2 bans "
            "automating inputs, FACEIT titles ban scripted input, and "
            "Blizzard titles expect one action per press. A Competitive "
            "Profile can't hold Sequences, but check your game's rules "
            "before using the Pedal in it.");
}

int PedalSession::defaultMultiPressWindow() {
  return static_cast<int>(GestureRecognizer::kDefaultMultiPressWindowMs);
}

// --- Applying edits --------------------------------------------------------

bool PedalSession::editProfile(int profile, const std::function<void(Profile&)>& edit) {
  if (!profileAt(profile)) return false;
  EditedProfiles candidate = edits_;
  edit(candidate.config.profiles[profile]);
  return applyEdit(candidate);
}

bool PedalSession::editSettings(const std::function<void(Settings&)>& edit) {
  if (!loaded_) return false;
  EditedProfiles candidate = edits_;
  edit(candidate.config.settings);
  return applyEdit(candidate);
}

bool PedalSession::applyEdit(const EditedProfiles& candidate) {
  // The Controller's own rules, so it is never sent a document it would
  // reject.
  ConfigError rejected;
  if (!validateConfig(candidate.config, &rejected)) {
    setError(QString::fromStdString(rejected.message));
    return false;
  }
  setError({});
  if (candidate.config == edits_.config) return true;
  edits_ = candidate;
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
  if (profile < 0 || profile >= static_cast<int>(edits_.config.profiles.size()))
    return nullptr;
  return &edits_.config.profiles[profile];
}

const Action* PedalSession::actionAt(int profile, int gesture) const {
  const Profile* p = profileAt(profile);
  if (!p || gesture < 0 || gesture >= kGestureCount) return nullptr;
  return &p->actions[gesture];
}
