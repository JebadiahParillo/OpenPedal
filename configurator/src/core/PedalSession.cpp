#include "PedalSession.h"

#include "Base64.h"
#include "KeyNames.h"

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

// The human-readable part of a reply: an error's message, else the reply.
QString errorMessage(const QByteArray& reply) {
  if (!reply.startsWith("ERR ")) return QString::fromUtf8(reply);
  const qsizetype space = reply.indexOf(' ', 4);
  return space < 0 ? QString::fromUtf8(errorCode(reply))
                   : QString::fromUtf8(reply.mid(space + 1));
}

}  // namespace

PedalSession::PedalSession(PedalLink& link, QObject* parent)
    : QObject(parent), link_(link) {
  connect(&link_, &PedalLink::stateChanged, this, &PedalSession::onLinkStateChanged);
  connect(&link_, &PedalLink::lineReceived, this, &PedalSession::onLine);
  connect(&link_, &PedalLink::errorOccurred, this, &PedalSession::onLinkError);
}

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
  readConfig();
}

void PedalSession::save() {
  if (state_ != State::Ready) return;
  setError({});
  setState(State::Saving);
  const std::vector<uint8_t> bytes = encodeConfig(config_);
  send("PUT CONFIG " +
           QByteArray::fromStdString(base64Encode(bytes.data(), bytes.size())),
       [this](const QByteArray& reply) { onSaved(reply); });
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
  link_.sendLine(queue_.head().line);
}

void PedalSession::onLine(const QByteArray& line) {
  if (line.startsWith('#')) return;  // a diagnostic, not a reply
  if (!awaitingReply_) return;       // nothing asked for it
  const Command command = queue_.dequeue();
  awaitingReply_ = false;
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

void PedalSession::linkLost() {
  queue_.clear();
  awaitingReply_ = false;
  const bool wasConnected = state_ != State::Disconnected;
  setState(State::Disconnected);
  if (closing_ || !wasConnected) return;
  setError(linkError_.isEmpty() ? tr("The Pedal disconnected.")
                                : tr("Lost the Pedal: %1").arg(linkError_));
}

void PedalSession::fail(const QString& error) {
  disconnectFromPedal();
  setError(error);
}

void PedalSession::onVersion(const QByteArray& reply) {
  if (!reply.startsWith("OK VERSION ")) {
    fail(tr("This doesn't answer like a MacroPedal (%1).").arg(errorMessage(reply)));
    return;
  }
  const QByteArray protocol = field(reply, "protocol");
  if (protocol != QByteArray::number(kProtocolVersion)) {
    fail(tr("The Pedal speaks protocol %1, but this Configurator speaks "
            "protocol %2. Update the one that is older.")
             .arg(QString::fromUtf8(protocol))
             .arg(kProtocolVersion));
    return;
  }
  firmwareVersion_ = QString::fromUtf8(field(reply, "firmware"));
  setError({});
  // Unsaved edits made while the link was down are kept, so they can still
  // be saved; reload() discards them.
  if (unsaved_) {
    setState(State::Ready);
    return;
  }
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
    fail(tr("The Pedal sent a configuration that is not valid base64."));
    return;
  }
  if (!decodeConfig(bytes.data(), bytes.size(), config, &invalid)) {
    fail(tr("The Pedal sent a configuration this Configurator can't use: %1")
             .arg(QString::fromStdString(invalid.message)));
    return;
  }
  config_ = config;
  loaded_ = true;
  unsaved_ = false;
  emit configChanged();
  setState(State::Ready);
}

void PedalSession::onSaved(const QByteArray& reply) {
  const bool inUse = reply == "OK" || errorCode(reply) == "STORAGE";
  if (!inUse) {
    setError(tr("The Pedal refused the change: %1").arg(errorMessage(reply)));
    setState(State::Ready);
    return;
  }
  if (reply != "OK") {
    setError(tr("The Pedal is using the change but could not store it, so it "
                "will be lost at the next power cut."));
  }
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
  const uint8_t m = profileAt(profile)->actions[kTap].shortcut.modifiers;
  return (m | (m >> 4)) & 0x0F;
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
  if (key <= 0 || key > 0xFF || modifiers < 0 || modifiers > 0xFF) {
    setError(tr("A Shortcut needs one key."));
    return false;
  }
  Config candidate = config_;
  Action& tap = candidate.profiles[profile].actions[kTap];
  tap = Action();
  tap.type = Action::kShortcut;
  tap.shortcut.modifiers = static_cast<uint8_t>(modifiers);
  tap.shortcut.key = static_cast<uint8_t>(key);

  // The Controller's own rules, so the Pedal never sees a document it would
  // reject.
  ConfigError rejected;
  if (!validateConfig(candidate, &rejected)) {
    setError(QString::fromStdString(rejected.message));
    return false;
  }

  setError({});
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
