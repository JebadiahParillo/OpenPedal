// The Configurator core's view of the Controller: it connects over a Pedal
// link, reads the configuration, lets the user edit it, and writes it back.
// No QML and no OS calls; the configuration document code is the Controller's
// own (Config.h), so validation matches what the Controller enforces.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QQueue>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

#include "Config.h"
#include "PedalLink.h"
#include "SessionTimer.h"

class PedalSession : public QObject {
  Q_OBJECT
  Q_PROPERTY(State state READ state NOTIFY stateChanged)
  Q_PROPERTY(QString error READ error NOTIFY errorChanged)
  Q_PROPERTY(QString firmwareVersion READ firmwareVersion NOTIFY statusChanged)
  Q_PROPERTY(int battery READ battery NOTIFY statusChanged)
  Q_PROPERTY(QString protocolWarning READ protocolWarning NOTIFY statusChanged)
  Q_PROPERTY(QStringList profileNames READ profileNames NOTIFY configChanged)
  Q_PROPERTY(int activeProfile READ activeProfile NOTIFY configChanged)
  Q_PROPERTY(bool hasUnsavedChanges READ hasUnsavedChanges NOTIFY configChanged)

 public:
  enum class State {
    Disconnected,  // no link to the Pedal
    Connecting,    // opening the link and checking the protocol version
    Reading,       // fetching the configuration
    Ready,         // the configuration is loaded and can be edited and saved
    Saving,        // writing the configuration to the Pedal
  };
  Q_ENUM(State)

  // Modifier bits, as the Shortcut stores them (left-hand HID modifiers).
  enum Modifier {
    Ctrl = macropedal::kModLeftCtrl,
    Shift = macropedal::kModLeftShift,
    Alt = macropedal::kModLeftAlt,
    Win = macropedal::kModLeftGui,
  };
  Q_ENUM(Modifier)

  // How long a link may take to open (a BLE scan and connection included)
  // before the session gives up: a sleeping or distant Pedal never answers.
  static constexpr int kOpenTimeoutMs = 30000;
  // How long to wait for a reply once the command has gone out, counted
  // from the last part of the command or reply the link reported moving.
  static constexpr int kReplyTimeoutMs = 5000;

  // Waits on a real timer.
  explicit PedalSession(PedalLink& link, QObject* parent = nullptr);
  // Waits on the given timer (tests run time by hand).
  PedalSession(PedalLink& link, SessionTimer& timer, QObject* parent = nullptr);
  ~PedalSession() override;

  State state() const { return state_; }
  // The latest problem, in words for people; empty when there is none.
  QString error() const { return error_; }
  // The connected Controller's firmware version; empty when disconnected.
  QString firmwareVersion() const { return firmwareVersion_; }
  // The Controller's battery level in percent, or -1 when it is unknown
  // (not measured yet, or disconnected).
  int battery() const { return battery_; }
  // Set when the last Controller tried speaks another protocol version;
  // kept after it disconnects, until a compatible one connects.
  QString protocolWarning() const { return protocolWarning_; }
  QStringList profileNames() const;
  int activeProfile() const;
  bool hasUnsavedChanges() const { return unsaved_; }
  // The configuration as last read or edited.
  const macropedal::Config& config() const { return config_; }
  // The configuration as the Controller holds it (without unsaved edits).
  const macropedal::Config& controllerConfig() const { return read_; }

  // Opens the link, checks the protocol version and reads the configuration.
  Q_INVOKABLE void connectToPedal();
  Q_INVOKABLE void disconnectFromPedal();
  // Reads the configuration again, discarding unsaved changes.
  Q_INVOKABLE void reload();
  // Writes the edited configuration to the Controller, keeping whichever
  // Profile it has active.
  Q_INVOKABLE void save();
  // Asks the Controller for its battery level and Active Profile. Does
  // nothing unless the session is Ready (it never interrupts a save).
  Q_INVOKABLE void refreshStatus();
  // Makes a Profile the Controller's Active Profile (not an edit: nothing
  // else changes). Sends nothing if it is already active or being
  // activated. Only while Ready, so it never slips into a save; returns
  // false otherwise or for a Profile the Controller doesn't have.
  bool setActiveProfile(int profile);

  // The Tap Gesture of a Profile.
  Q_INVOKABLE bool tapIsShortcut(int profile) const;
  // The Tap Shortcut's modifiers as Modifier bits (right-hand modifiers
  // count as their left-hand twins), and its HID key usage.
  Q_INVOKABLE int tapModifiers(int profile) const;
  Q_INVOKABLE int tapKey(int profile) const;
  // What Tap does, e.g. "Ctrl+Shift+M", "A Media Key" or "Nothing".
  Q_INVOKABLE QString tapDescription(int profile) const;
  // Binds a Shortcut (Modifier bits plus a HID key usage) to a Profile's Tap.
  // A modifier that was already held keeps its side (left or right).
  // Refuses, explaining why in error(), anything the Controller would reject.
  Q_INVOKABLE bool setTapShortcut(int profile, int modifiers, int key);

  // A Profile's Game Match: the executable name of the game it is for, or
  // empty if it has none.
  Q_INVOKABLE QString gameMatch(int profile) const;
  // Sets a Profile's Game Match from an executable's name or whole path
  // (only the file name is kept); empty clears it. Refuses, explaining why
  // in error(), anything the Controller would reject.
  Q_INVOKABLE bool setGameMatch(int profile, const QString& executable);

 signals:
  void stateChanged();
  void errorChanged();
  void configChanged();
  // The firmware version, battery or protocol warning changed.
  void statusChanged();
  // A save finished and the Controller is using the new configuration.
  void saved();

 private:
  PedalSession(PedalLink& link, std::unique_ptr<SessionTimer> ownTimer,
               SessionTimer* timer, QObject* parent);

  using ReplyHandler = std::function<void(const QByteArray& reply)>;
  struct Command {
    QByteArray line;
    ReplyHandler onReply;
  };

  void send(const QByteArray& line, ReplyHandler onReply);
  void sendNext();
  void onLinkStateChanged(PedalLink::State state);
  void onLine(const QByteArray& line);
  void onVersion(const QByteArray& reply);
  void readConfig();
  void onConfig(const QByteArray& reply);
  void onStatusBeforeSave(const QByteArray& reply);
  void onStatusAfterRead(const QByteArray& reply);
  void onStatus(const QByteArray& reply);
  // Takes the battery and Active Profile from an "OK STATUS" reply; false
  // if the reply isn't one.
  bool applyStatus(const QByteArray& reply);
  void onTransferProgress();
  void onTimerExpired();
  void setStatus(const QString& firmwareVersion, int battery);
  void setProtocolWarning(const QString& warning);
  void onSaved(const QByteArray& reply);
  void onActivated(int profile, const QByteArray& reply);
  void onLinkError(const QString& message);
  void linkLost();
  // Gives up on the link: closes it and shows why.
  void fail(const QString& error);

  void setState(State state);
  void setError(const QString& error);
  const macropedal::Profile* profileAt(int profile) const;
  // Makes an edited configuration current if the Controller would accept it;
  // otherwise shows why and keeps the current one.
  bool applyEdit(const macropedal::Config& candidate);

  PedalLink& link_;
  std::unique_ptr<SessionTimer> ownTimer_;  // when none was given
  SessionTimer& timer_;
  State state_ = State::Disconnected;
  QString error_;
  QString firmwareVersion_;
  int battery_ = -1;
  QString protocolWarning_;
  macropedal::Config config_;  // as edited
  macropedal::Config read_;    // as the Controller last had it
  bool loaded_ = false;
  bool unsaved_ = false;
  bool closing_ = false;     // we are closing the link on purpose
  QString linkError_;        // why the link last failed, if it said

  int activating_ = -1;       // the Profile the last SET ACTIVE sent is for
  int activationsInFlight_ = 0;

  QQueue<Command> queue_;
  bool awaitingReply_ = false;
};
