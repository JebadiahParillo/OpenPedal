// The Controller core: turns timestamped Pedal edges and ticks into HID
// reports, using the Active Profile of the configuration it stores, and runs
// configuration commands. Portable C++11 with no Arduino, Bluefruit, filesystem or timer
// dependencies; time is always passed in. It never blocks.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

#include "Config.h"
#include "GestureRecognizer.h"
#include "Hid.h"
#include "Random.h"
#include "SequencePlayer.h"
#include "Version.h"

namespace macropedal {

// Everything the core asks of the board. The board adapter implements this
// with Bluefruit HID and LittleFS; host tests implement it with a recorder.
class ControllerOutput {
 public:
  virtual void sendKeyboardReport(const KeyboardReport& report) = 0;
  // A consumer-control report: usage (a MediaKey) is pressed, or 0 releases
  // it. Sent over the same Bluetooth HID link as the keyboard reports.
  virtual void sendConsumerReport(uint16_t usage) = 0;
  // Persist this serialized configuration so it survives power loss.
  // Returns false if it could not be saved.
  virtual bool saveConfig(const uint8_t* data, size_t length) = 0;
  // The Idle Timeout has passed: enter Sleep, waking on a Pedal press. The
  // board may decline (returning false), for example while USB-powered; the
  // core then asks again on every tick until it accepts or the Pedal is used.
  virtual bool requestSleep() = 0;
  // The battery level changed; publish it (the BLE Battery Service).
  virtual void reportBatteryLevel(uint8_t percent) = 0;
  // FORGET: delete every Bluetooth bond, so the Pedal can pair with another
  // computer. The board does it after the command's reply has been sent, so
  // a FORGET that arrived over BLE still gets its reply.
  virtual void forgetPairing() = 0;
  // A Profile Cycle made this Profile active: blink the LED `number` times
  // (the Profile's 1-based number, 1 for the first). The board does it
  // without blocking, cutting short any blink still in progress.
  virtual void blinkProfileNumber(uint8_t number) = 0;

 protected:
  ~ControllerOutput() {}
};

class Controller {
 public:
  // Edges closer together than this after an accepted edge are contact bounce.
  static const uint32_t kDebounceMs = 30;
  // How long a Shortcut's keys stay down before the release report, long
  // enough for games that poll key state once per frame to see the press.
  static const uint32_t kShortcutHoldMs = 40;
  // In a Sequence, how long after a key's release the next step starts, so a
  // game polling once per frame also sees the key go up (and a repeated
  // character registers twice).
  static const uint32_t kKeyGapMs = 40;
  // A press held this long is a Long Press (when the Profile binds one).
  static const uint32_t kLongPressMs = GestureRecognizer::kLongPressMs;
  // With Profile Cycle enabled, a press held this long steps the Active
  // Profile to the next one, wrapping. While it is enabled, a Long Press
  // runs on its release (before this), so a Profile Cycle never runs one.
  // Hold Profiles never cycle: there a long press is push-to-talk.
  // A Gesture recognised on the press itself (a Tap in a Profile binding no
  // other Gesture, or the last press of a Triple Press) still runs first.
  static const uint32_t kProfileCycleMs = 3000;
  // Multi-press Window used when the Active Profile does not override it.
  static const uint32_t kDefaultMultiPressWindowMs =
      GestureRecognizer::kDefaultMultiPressWindowMs;
  // Longest command line a transport must accept: a PUT CONFIG carrying the
  // largest configuration, base64-encoded.
  static const size_t kMaxCommandLength =
      sizeof("PUT CONFIG ") - 1 + (kMaxConfigBytes + 2) / 3 * 4;
  // The reply a transport sends, without running anything, for a command
  // longer than kMaxCommandLength (which it has read and thrown away).
  static const char kCommandTooLongReply[];

  // random drives Pause variation; the board backs it with its hardware
  // RNG. Without one (in tests), a fixed-seed generator is used, so Pauses
  // vary the same way on every run.
  explicit Controller(ControllerOutput& output);
  Controller(ControllerOutput& output, RandomSource& random);

  // At boot, after loading the configuration: the Pedal's level and the
  // time. A Pedal already down is the press that woke the Controller from
  // Sleep (or one held at power-up); it is dropped, never sent late, and
  // only presses after its release count. The Idle Timeout starts here (or
  // at the first tick, if start is never called).
  void start(bool pedalDown, uint32_t nowMs);

  // The raw Pedal level changed (true = pressed) at time nowMs.
  void pedalChanged(bool down, uint32_t nowMs);
  // Periodic tick with the current time; advances timed behaviour and
  // requests Sleep once the Idle Timeout has passed with no Pedal activity.
  void tick(uint32_t nowMs);
  // The Bluetooth link to the computer dropped. The computer lets go of
  // every key it held, so a Hold in progress ends here: its key is not
  // pressed again on reconnecting, even if the Pedal is still down.
  void linkLost();

  // The board measured the battery at this voltage. The level is reported to
  // the board when it changes, and shown by STATUS.
  void batteryMeasured(uint16_t millivolts);

  // At boot: restores the configuration the board saved. Returns false, and
  // keeps the out-of-box configuration, if it is missing or invalid.
  bool loadSavedConfig(const uint8_t* data, size_t length);
  // At first boot: turns the prototype firmware's "MODIFIER,key" file into
  // the out-of-box configuration with that Shortcut on Tap and no other
  // Gesture bound, and saves it. Unbinding the media Default Profile's
  // Double and Long Press keeps the prototype's behaviour: the Shortcut is
  // sent on the press, with no Multi-press Window to wait for.
  // Returns false if the text can't be translated (changing nothing) or the
  // result could not be saved; the board should keep the file either way.
  bool migrateLegacyConfig(const std::string& text);

  // Runs one configuration command line and returns its one-line reply.
  // Commands: VERSION, STATUS, GET CONFIG, PUT CONFIG <base64>,
  // SET ACTIVE <index>, RESET, FORGET. Replies start with OK or ERR <code>; see
  // docs/configuration-protocol.md.
  std::string execute(const std::string& command);

 private:
  Controller(ControllerOutput& output, RandomSource* random);
  void settle(uint32_t nowMs);
  void startIdleClock(uint32_t nowMs);
  bool busy() const;
  void sleepIfIdle(uint32_t nowMs);
  // Profile Cycle is enabled and the Active Profile is not a Hold Profile.
  bool profileCycleActive() const;
  // A Profile Cycle is due: the Pedal has been down kProfileCycleMs.
  bool profileCycleDue(uint32_t nowMs) const;
  void cycleProfile();
  // Runs the Action bound to a recognised Gesture (a Hold never is: settle()
  // runs it).
  void perform(Gesture gesture, uint32_t nowMs);
  void startHold();
  void endHold();
  void advanceSequence(uint32_t nowMs);
  void stopSequence();
  void sendShortcutDown(const Shortcut& shortcut);
  void sendRelease();
  void sendMediaKey(uint16_t usage, uint32_t nowMs);

  std::string putConfig(const std::string& payload);
  std::string setActiveProfile(const std::string& argument);
  std::string resetToDefaults();
  bool save();
  // Replies OK, or ERR STORAGE if the board could not save the change.
  std::string saveAndReply();
  void loadActiveProfile();

  ControllerOutput& output_;
  XorShiftRandom fallbackRandom_;
  RandomSource* random_;  // fallbackRandom_ unless the board supplied one
  SequencePlayer sequence_;

  StoredConfig config_;
  Profile activeProfile_;
  GestureRecognizer gestures_;
  // The Active Profile's Hold: it binds no other Gesture, so the Pedal's
  // edges press and release its Shortcut directly, without the recognizer.
  bool holdProfile_;
  Shortcut holdShortcut_;
  bool holding_;  // holdShortcut_ is down

  bool rawDown_;
  bool down_;
  bool hasAcceptedEdge_;
  uint32_t lastEdgeMs_;

  bool profileCycleEnabled_;  // the setting, read with the configuration
  // The current press may still become a Profile Cycle: it began (after the
  // wake press) at pressedAtMs_ and has not cycled yet.
  bool cycleArmed_;
  uint32_t pressedAtMs_;

  bool releasePending_;
  uint32_t releaseAtMs_;
  // A Media Key is down; its consumer release is due at mediaReleaseAtMs_.
  // Separate from releasePending_: consumer and keyboard reports never
  // release each other's keys.
  bool mediaReleasePending_;
  uint32_t mediaReleaseAtMs_;

  bool ignoreWakeRelease_;  // the Pedal is still down from the wake press
  bool idleClockStarted_;
  uint32_t lastActivityMs_;  // the last accepted Pedal edge, or start
  bool sleepAccepted_;

  bool batteryKnown_;
  uint8_t batteryPercent_;
};

}  // namespace macropedal
