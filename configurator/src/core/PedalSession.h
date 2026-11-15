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
#include <QVariantList>
#include <QVariantMap>

#include <functional>
#include <memory>

#include "Config.h"
#include "PedalLink.h"
#include "ProfileEdits.h"
#include "SessionTimer.h"

class PedalSession : public QObject {
  Q_OBJECT
  Q_PROPERTY(State state READ state NOTIFY stateChanged)
  Q_PROPERTY(QString error READ error NOTIFY errorChanged)
  Q_PROPERTY(QString firmwareVersion READ firmwareVersion NOTIFY statusChanged)
  Q_PROPERTY(int battery READ battery NOTIFY statusChanged)
  Q_PROPERTY(QString protocolWarning READ protocolWarning NOTIFY statusChanged)
  Q_PROPERTY(bool loaded READ loaded NOTIFY configChanged)
  Q_PROPERTY(QStringList profileNames READ profileNames NOTIFY configChanged)
  Q_PROPERTY(int activeProfile READ activeProfile NOTIFY configChanged)
  Q_PROPERTY(int defaultProfile READ defaultProfile NOTIFY configChanged)
  Q_PROPERTY(int idleTimeoutSeconds READ idleTimeoutSeconds NOTIFY configChanged)
  Q_PROPERTY(bool profileCycleEnabled READ profileCycleEnabled NOTIFY configChanged)
  Q_PROPERTY(bool hasUnsavedChanges READ hasUnsavedChanges NOTIFY configChanged)
  Q_PROPERTY(QVariantList mediaKeyChoices READ mediaKeyChoices CONSTANT)
  Q_PROPERTY(QString competitiveWarning READ competitiveWarning CONSTANT)
  Q_PROPERTY(int defaultMultiPressWindow READ defaultMultiPressWindow CONSTANT)
  Q_PROPERTY(int maxProfiles READ maxProfiles CONSTANT)
  Q_PROPERTY(int maxSequenceSteps READ maxSequenceSteps CONSTANT)
  Q_PROPERTY(int maxTextStepChars READ maxTextStepChars CONSTANT)
  Q_PROPERTY(int maxIdleTimeoutSeconds READ maxIdleTimeoutSeconds CONSTANT)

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

  enum Gesture {
    Tap = macropedal::kTap,
    LongPress = macropedal::kLongPress,
    DoublePress = macropedal::kDoublePress,
    TriplePress = macropedal::kTriplePress,
  };
  Q_ENUM(Gesture)

  // An Action map's type (see ActionMaps.h).
  enum ActionType {
    NoAction = macropedal::Action::kNone,
    ShortcutAction = macropedal::Action::kShortcut,
    SequenceAction = macropedal::Action::kSequence,
    HoldAction = macropedal::Action::kHold,
    MediaKeyAction = macropedal::Action::kMediaKey,
  };
  Q_ENUM(ActionType)

  // A Sequence step map's type.
  enum StepType {
    ShortcutStep = macropedal::SequenceStep::kShortcut,
    TextStep = macropedal::SequenceStep::kText,
    PauseStep = macropedal::SequenceStep::kPause,
  };
  Q_ENUM(StepType)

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
  // Whether a configuration has been read (it stays after disconnecting).
  bool loaded() const { return loaded_; }
  QStringList profileNames() const;
  int activeProfile() const;
  // The Profile the Configurator activates when the program in front
  // matches no other Profile's Game Match.
  int defaultProfile() const;
  bool hasUnsavedChanges() const { return unsaved_; }
  // The configuration as last read or edited.
  const macropedal::Config& config() const { return edits_.config; }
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

  // Every edit below changes the configuration only if the Controller would
  // accept the result; otherwise it changes nothing, explains why in
  // error() and returns false (or -1). Edits wait, unsaved, until save().

  // --- Actions: one per Gesture, as maps (see ActionMaps.h) ---
  Q_INVOKABLE QVariantMap action(int profile, int gesture) const;
  Q_INVOKABLE bool setAction(int profile, int gesture, const QVariantMap& action);
  // What a Gesture does, e.g. "Ctrl+Shift+M", "Play/Pause" or "Nothing".
  Q_INVOKABLE QString actionDescription(int profile, int gesture) const;
  // Binds a Shortcut (Modifier bits plus a HID key usage) to a Profile's Tap.
  // A modifier that was already held keeps its side (left or right).
  bool setTapShortcut(int profile, int modifiers, int key);

  // --- Profile fields ---
  Q_INVOKABLE bool renameProfile(int profile, const QString& name);
  // A Competitive Profile may hold only Shortcuts, Holds and Media Keys.
  Q_INVOKABLE bool competitive(int profile) const;
  Q_INVOKABLE bool setCompetitive(int profile, bool competitive);
  // Whether a Sequence's Pauses vary randomly (by about 15 %).
  Q_INVOKABLE bool pauseVariation(int profile) const;
  Q_INVOKABLE bool setPauseVariation(int profile, bool vary);
  // The Multi-press Window in ms; 0 means the Controller's default.
  Q_INVOKABLE int multiPressWindow(int profile) const;
  Q_INVOKABLE bool setMultiPressWindow(int profile, int ms);

  // A Profile's Game Match: the executable name of the game it is for, or
  // empty if it has none.
  Q_INVOKABLE QString gameMatch(int profile) const;
  // Sets a Profile's Game Match from an executable's name or whole path
  // (only the file name is kept); empty clears it. Refuses, explaining why
  // in error(), anything the Controller would reject.
  Q_INVOKABLE bool setGameMatch(int profile, const QString& executable);

  // --- The Profile list ---
  // Adds an empty "New Profile" at the end; returns its index, or -1.
  Q_INVOKABLE int addProfile();
  // Copies a Profile, all but its Game Match, to just after it; returns the
  // copy's index, or -1.
  Q_INVOKABLE int duplicateProfile(int profile);
  // Removes a Profile. The Active and Default Profiles stay on the Profiles
  // they were; see EditedProfiles::remove for when one of them goes.
  Q_INVOKABLE bool removeProfile(int profile);
  // Moves a Profile to index to, shifting the ones between.
  Q_INVOKABLE bool moveProfile(int from, int to);

  // --- Settings (for the whole Pedal, not one Profile) ---
  // How long the Controller waits with no presses before it Sleeps, in
  // seconds; 0 means it never Sleeps. -1 until the configuration is read.
  int idleTimeoutSeconds() const;
  Q_INVOKABLE bool setIdleTimeoutSeconds(int seconds);
  // Whether holding the Pedal 3 s or more steps to the next Profile.
  bool profileCycleEnabled() const;
  Q_INVOKABLE bool setProfileCycleEnabled(bool enabled);
  // Makes a Profile the Default Profile (see defaultProfile()).
  Q_INVOKABLE bool setDefaultProfile(int profile);

  // --- Pairing ---
  // Asks the Controller to delete every Bluetooth pairing, so another
  // computer can pair with it; its configuration (and any unsaved edits)
  // are left alone. Only while Ready; returns false otherwise. Once the
  // Controller agrees it emits pairingForgotten(); a refusal is shown in
  // error(). Over Bluetooth the Controller then drops the link, which is
  // expected and not reported as an error; over USB the link stays open.
  Q_INVOKABLE bool forgetPairing();
  // True while the link has just closed because the Controller dropped it
  // after forgetting its pairings (until the next connection attempt).
  bool droppedAfterForget() const { return droppedAfterForget_; }

  // --- Fixed choices for the editor ---
  // The Media Keys the Controller supports: maps with usage and name.
  static QVariantList mediaKeyChoices();
  // Why some games forbid Sequences, shown beside the Competitive switch.
  static QString competitiveWarning();
  // The Multi-press Window the Controller uses when a Profile sets none.
  static int defaultMultiPressWindow();
  // The Controller's limits.
  static int maxProfiles() { return int(macropedal::kMaxProfiles); }
  static int maxSequenceSteps() { return int(macropedal::kMaxSequenceSteps); }
  static int maxTextStepChars() { return int(macropedal::kMaxTextStepChars); }
  // The longest Idle Timeout the document holds (it stores milliseconds).
  static int maxIdleTimeoutSeconds() { return int(UINT32_MAX / 1000u); }

 signals:
  void stateChanged();
  void errorChanged();
  void configChanged();
  // The firmware version, battery or protocol warning changed.
  void statusChanged();
  // A save finished and the Controller is using the new configuration.
  void saved();
  // The Controller agreed to delete its pairings.
  void pairingForgotten();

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
  void onForgotten(const QByteArray& reply);
  void onLinkError(const QString& message);
  void linkLost();
  // Gives up on the link: closes it and shows why.
  void fail(const QString& error);

  void setState(State state);
  void setError(const QString& error);
  const macropedal::Profile* profileAt(int profile) const;
  // The Action bound to a Profile's Gesture, or null if there is none such.
  const macropedal::Action* actionAt(int profile, int gesture) const;
  // Makes an edited configuration current if the Controller would accept it;
  // otherwise shows why and keeps the current one.
  bool applyEdit(const EditedProfiles& candidate);
  // Edits one Profile of a copy of the configuration, then applies it.
  bool editProfile(int profile, const std::function<void(macropedal::Profile&)>& edit);
  // Edits the settings of a copy of the configuration, then applies it.
  bool editSettings(const std::function<void(macropedal::Settings&)>& edit);
  // Moves the edited Active Profile to wherever the Profile the Controller
  // has active (by its own index) now sits.
  void followControllerActiveProfile(int active);

  PedalLink& link_;
  std::unique_ptr<SessionTimer> ownTimer_;  // when none was given
  SessionTimer& timer_;
  State state_ = State::Disconnected;
  QString error_;
  QString firmwareVersion_;
  int battery_ = -1;
  QString protocolWarning_;
  EditedProfiles edits_;     // as edited
  macropedal::Config read_;  // as the Controller last had it
  bool loaded_ = false;
  bool unsaved_ = false;
  bool closing_ = false;     // we are closing the link on purpose
  // FORGET was just agreed to: a Bluetooth link is about to drop. Cleared
  // by the next reply, since by then the link has stayed up (USB).
  bool forgetDropExpected_ = false;
  bool droppedAfterForget_ = false;
  QString linkError_;        // why the link last failed, if it said

  int activating_ = -1;       // the Profile the last SET ACTIVE sent is for
  int activationsInFlight_ = 0;

  QQueue<Command> queue_;
  bool awaitingReply_ = false;
};
