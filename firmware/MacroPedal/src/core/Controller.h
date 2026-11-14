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
#include "Version.h"

namespace macropedal {

// Everything the core asks of the board. The board adapter implements this
// with Bluefruit HID and LittleFS; host tests implement it with a recorder.
class ControllerOutput {
 public:
  virtual void sendKeyboardReport(const KeyboardReport& report) = 0;
  // Persist this serialized configuration so it survives power loss.
  // Returns false if it could not be saved.
  virtual bool saveConfig(const uint8_t* data, size_t length) = 0;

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
  // A press held this long is a Long Press (when the Profile binds one).
  static const uint32_t kLongPressMs = GestureRecognizer::kLongPressMs;
  // Multi-press Window used when the Active Profile does not override it.
  static const uint32_t kDefaultMultiPressWindowMs = 300;
  // Longest command line a transport must accept: a PUT CONFIG carrying the
  // largest configuration, base64-encoded.
  static const size_t kMaxCommandLength =
      sizeof("PUT CONFIG ") - 1 + (kMaxConfigBytes + 2) / 3 * 4;

  explicit Controller(ControllerOutput& output);

  // The raw Pedal level changed (true = pressed) at time nowMs.
  void pedalChanged(bool down, uint32_t nowMs);
  // Periodic tick with the current time; advances timed behaviour.
  void tick(uint32_t nowMs);

  // At boot: restores the configuration the board saved. Returns false, and
  // keeps the out-of-box configuration, if it is missing or invalid.
  bool loadSavedConfig(const uint8_t* data, size_t length);
  // At first boot: turns the prototype firmware's "MODIFIER,key" file into
  // the out-of-box configuration with that Shortcut on Tap, and saves it.
  // Returns false if the text can't be translated (changing nothing) or the
  // result could not be saved; the board should keep the file either way.
  bool migrateLegacyConfig(const std::string& text);

  // Runs one configuration command line and returns its one-line reply.
  // Commands: VERSION, STATUS, GET CONFIG, PUT CONFIG <base64>,
  // SET ACTIVE <index>, RESET. Replies start with OK or ERR <code>; see
  // docs/configuration-protocol.md.
  std::string execute(const std::string& command);

 private:
  void settle(uint32_t nowMs);
  // Runs the Action the Active Profile binds to a recognised Gesture.
  void onGesture(Gesture gesture, uint32_t nowMs);
  // Runs an Action. Today only Shortcuts; Sequence, Hold and Media Key
  // executors plug in here.
  void perform(const Action& action, uint32_t nowMs);
  void sendShortcutDown(const Shortcut& shortcut);
  void sendRelease();

  std::string putConfig(const std::string& payload);
  std::string setActiveProfile(const std::string& argument);
  std::string resetToDefaults();
  bool save();
  // Replies OK, or ERR STORAGE if the board could not save the change.
  std::string saveAndReply();
  void loadActiveProfile();

  ControllerOutput& output_;

  StoredConfig config_;
  Profile activeProfile_;
  GestureRecognizer gestures_;

  bool rawDown_;
  bool down_;
  bool hasAcceptedEdge_;
  uint32_t lastEdgeMs_;

  bool releasePending_;
  uint32_t releaseAtMs_;
};

}  // namespace macropedal
