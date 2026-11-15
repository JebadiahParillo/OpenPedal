// The configuration document: every Profile plus global settings, and its
// versioned binary serialization. Shared by the Controller firmware and the
// Configurator, so both sides encode, decode and validate identically.
// Portable C++11: no Arduino dependencies.
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

#include "Hid.h"

namespace macropedal {

// Limits the Controller enforces on every put.
const size_t kMaxProfiles = 32;
const size_t kMaxSequenceSteps = 64;
const size_t kMaxTextStepChars = 128;
// Profile names and Game Matches are stored with a one-byte length.
const size_t kMaxStringBytes = 255;
// Upper bound on the serialized document. The XIAO's internal filesystem is
// about 28 KB and a safe rewrite briefly holds two copies, alongside the
// Bluetooth bonds. This comfortably fits 32 Profiles of Shortcuts and a few
// long Sequences, but not every limit maxed out at once.
const size_t kMaxConfigBytes = 8 * 1024;

enum Gesture {
  kTap = 0,
  kLongPress = 1,
  kDoublePress = 2,
  kTriplePress = 3,
  kGestureCount = 4,
};

const char* gestureName(Gesture gesture);

struct SequenceStep {
  enum Type : uint8_t { kShortcut = 1, kText = 2, kPause = 3 };

  SequenceStep() : type(kShortcut), shortcut(), pauseMs(0) {}

  Type type;
  Shortcut shortcut;  // kShortcut
  std::string text;   // kText, US layout
  uint16_t pauseMs;   // kPause

  bool operator==(const SequenceStep& other) const;
  bool operator!=(const SequenceStep& other) const { return !(*this == other); }
};

struct Action {
  enum Type : uint8_t {
    kNone = 0,
    kShortcut = 1,
    kSequence = 2,
    kHold = 3,
    kMediaKey = 4,
  };

  Action() : type(kNone), shortcut(), mediaKey(0) {}

  Type type;
  Shortcut shortcut;                // kShortcut, kHold
  std::vector<SequenceStep> steps;  // kSequence
  uint16_t mediaKey;                // kMediaKey: consumer-control usage

  bool operator==(const Action& other) const;
  bool operator!=(const Action& other) const { return !(*this == other); }
};

struct Profile {
  Profile() : competitive(false), pauseVariation(true), multiPressWindowMs(0) {}

  std::string name;
  std::string gameMatch;  // executable name; only the Configurator reads it
  bool competitive;
  bool pauseVariation;
  uint16_t multiPressWindowMs;  // 0 = the Controller's default (300 ms)
  Action actions[kGestureCount];  // the Action bound to each Gesture

  bool operator==(const Profile& other) const;
  bool operator!=(const Profile& other) const { return !(*this == other); }
};

struct Settings {
  Settings()
      : idleTimeoutMs(10 * 60 * 1000), profileCycleEnabled(false),
        defaultProfile(0) {}

  uint32_t idleTimeoutMs;  // 0 = never Sleep
  bool profileCycleEnabled;
  uint8_t defaultProfile;

  bool operator==(const Settings& other) const;
};

struct Config {
  Config() : activeProfile(0) {}

  std::vector<Profile> profiles;
  Settings settings;
  uint8_t activeProfile;

  bool operator==(const Config& other) const;
  bool operator!=(const Config& other) const { return !(*this == other); }
};

// Why a configuration was rejected. code is the protocol's error code.
struct ConfigError {
  enum Code { kNone, kFormat, kVersion, kLimit, kRule };

  ConfigError() : code(kNone) {}

  Code code;
  std::string message;
};

const char* errorCodeName(ConfigError::Code code);

// The out-of-box configuration: a single Default Profile of media controls
// (Tap = play/pause, Double Press = next track, Long Press = mute).
Config defaultConfig();

// Serializes a configuration. Does not validate; see validateConfig.
std::vector<uint8_t> encodeConfig(const Config& config);

// Checks a serialized configuration exactly as the Controller does on a put:
// format, version, size, limits and Profile rules. Decodes one Profile at a
// time, so it needs little memory.
bool checkConfig(const uint8_t* data, size_t length, ConfigError* error);

// Checks a configuration against the same rules (by encoding it).
bool validateConfig(const Config& config, ConfigError* error);

// Decodes and checks a whole serialized configuration.
bool decodeConfig(const uint8_t* data, size_t length, Config& out,
                  ConfigError* error);

// A checked serialized configuration, as the Controller stores it. Only one
// Profile at a time is ever decoded from it, to bound memory use.
class StoredConfig {
 public:
  // Starts out holding config, which must be valid.
  explicit StoredConfig(const Config& config);

  // Takes candidate's bytes (swapping them in) if they pass checkConfig;
  // otherwise leaves both unchanged and explains why in error.
  bool replaceWith(std::vector<uint8_t>& candidate, ConfigError* error);

  const std::vector<uint8_t>& bytes() const { return bytes_; }
  uint8_t profileCount() const;
  uint8_t activeProfile() const;
  void setActiveProfile(uint8_t index);
  Profile decodeProfile(uint8_t index) const;
  uint32_t idleTimeoutMs() const;
  bool profileCycleEnabled() const;

 private:
  std::vector<uint8_t> bytes_;
};

}  // namespace macropedal
