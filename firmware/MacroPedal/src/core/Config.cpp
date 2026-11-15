#include "Config.h"

#include "Version.h"

namespace macropedal {

// Serialized layout (all integers little-endian, strings are a length byte
// followed by that many bytes):
//
//   "MPCF"  u8 version  u8 activeProfile  u8 defaultProfile
//   u8 settingsFlags (bit 0: Profile Cycle)  u32 idleTimeoutMs
//   u8 profileCount, then each Profile:
//     str name  str gameMatch
//     u8 profileFlags (bit 0: Competitive, bit 1: Pause variation)
//     u16 multiPressWindowMs
//     four Actions (Tap, Long Press, Double Press, Triple Press):
//       u8 type, then
//         Shortcut / Hold: u8 modifiers  u8 key
//         Media Key:       u16 usage
//         Sequence:        u8 stepCount, then each step:
//           u8 type, then Shortcut: u8 modifiers u8 key | Text: str |
//           Pause: u16 ms
namespace {

const uint8_t kMagic[4] = {'M', 'P', 'C', 'F'};
const size_t kVersionOffset = 4;
const size_t kActiveProfileOffset = 5;
const size_t kDefaultProfileOffset = 6;
const size_t kSettingsFlagsOffset = 7;
const size_t kIdleTimeoutOffset = 8;
const size_t kProfileCountOffset = 12;
const size_t kHeaderSize = 13;

const uint8_t kSettingsProfileCycle = 0x01;
const uint8_t kProfileCompetitive = 0x01;
const uint8_t kProfilePauseVariation = 0x02;

// Counts and lengths are stored in one byte. Anything larger is cut to 255
// here; validateConfig rejects such documents before they are encoded.
uint8_t clampToByte(size_t n) {
  return static_cast<uint8_t>(n > 255 ? 255 : n);
}

class Writer {
 public:
  explicit Writer(std::vector<uint8_t>& out) : out_(out) {}
  void u8(uint8_t v) { out_.push_back(v); }
  void u16(uint16_t v) {
    u8(static_cast<uint8_t>(v));
    u8(static_cast<uint8_t>(v >> 8));
  }
  void u32(uint32_t v) {
    u16(static_cast<uint16_t>(v));
    u16(static_cast<uint16_t>(v >> 16));
  }
  void str(const std::string& s) {
    const uint8_t length = clampToByte(s.size());
    u8(length);
    out_.insert(out_.end(), s.begin(), s.begin() + length);
  }
  void shortcut(const Shortcut& s) {
    u8(s.modifiers);
    u8(s.key);
  }

 private:
  std::vector<uint8_t>& out_;
};

class Reader {
 public:
  Reader(const uint8_t* data, size_t length, size_t position)
      : data_(data), length_(length), position_(position), ok_(true) {}

  bool ok() const { return ok_; }
  bool atEnd() const { return position_ == length_; }

  uint8_t u8() {
    if (!ok_ || position_ >= length_) {
      ok_ = false;
      return 0;
    }
    return data_[position_++];
  }
  uint16_t u16() {
    const uint16_t lo = u8();
    return static_cast<uint16_t>(lo | (u8() << 8));
  }
  uint32_t u32() {
    const uint32_t lo = u16();
    return lo | (static_cast<uint32_t>(u16()) << 16);
  }
  std::string str() {
    const size_t n = u8();
    if (!ok_ || length_ - position_ < n) {
      ok_ = false;
      return std::string();
    }
    std::string s(reinterpret_cast<const char*>(data_ + position_), n);
    position_ += n;
    return s;
  }
  Shortcut shortcut() {
    Shortcut s;
    s.modifiers = u8();
    s.key = u8();
    return s;
  }

 private:
  const uint8_t* data_;
  size_t length_;
  size_t position_;
  bool ok_;
};

void writeAction(Writer& w, const Action& action) {
  w.u8(action.type);
  switch (action.type) {
    case Action::kShortcut:
    case Action::kHold:
      w.shortcut(action.shortcut);
      break;
    case Action::kMediaKey:
      w.u16(action.mediaKey);
      break;
    case Action::kSequence:
      w.u8(clampToByte(action.steps.size()));
      for (size_t i = 0; i < action.steps.size() && i < 255; ++i) {
        const SequenceStep& step = action.steps[i];
        w.u8(step.type);
        if (step.type == SequenceStep::kShortcut) w.shortcut(step.shortcut);
        if (step.type == SequenceStep::kText) w.str(step.text);
        if (step.type == SequenceStep::kPause) w.u16(step.pauseMs);
      }
      break;
    case Action::kNone:
      break;
  }
}

void writeProfile(Writer& w, const Profile& profile) {
  w.str(profile.name);
  w.str(profile.gameMatch);
  w.u8((profile.competitive ? kProfileCompetitive : 0) |
       (profile.pauseVariation ? kProfilePauseVariation : 0));
  w.u16(profile.multiPressWindowMs);
  for (int g = 0; g < kGestureCount; ++g) writeAction(w, profile.actions[g]);
}

bool readAction(Reader& r, Action& action) {
  action = Action();
  const uint8_t type = r.u8();
  switch (type) {
    case Action::kNone:
      break;
    case Action::kShortcut:
    case Action::kHold:
      action.shortcut = r.shortcut();
      break;
    case Action::kMediaKey:
      action.mediaKey = r.u16();
      break;
    case Action::kSequence: {
      const uint8_t count = r.u8();
      for (uint8_t i = 0; i < count && r.ok(); ++i) {
        SequenceStep step;
        const uint8_t stepType = r.u8();
        if (stepType == SequenceStep::kShortcut) {
          step.shortcut = r.shortcut();
        } else if (stepType == SequenceStep::kText) {
          step.text = r.str();
        } else if (stepType == SequenceStep::kPause) {
          step.pauseMs = r.u16();
        } else {
          return false;
        }
        step.type = static_cast<SequenceStep::Type>(stepType);
        action.steps.push_back(step);
      }
      break;
    }
    default:
      return false;
  }
  action.type = static_cast<Action::Type>(type);
  return r.ok();
}

bool readProfile(Reader& r, Profile& profile) {
  profile.name = r.str();
  profile.gameMatch = r.str();
  const uint8_t flags = r.u8();
  profile.competitive = (flags & kProfileCompetitive) != 0;
  profile.pauseVariation = (flags & kProfilePauseVariation) != 0;
  profile.multiPressWindowMs = r.u16();
  for (int g = 0; g < kGestureCount; ++g)
    if (!readAction(r, profile.actions[g])) return false;
  return r.ok();
}

bool fail(ConfigError* error, ConfigError::Code code,
          const std::string& message) {
  if (error) {
    error->code = code;
    error->message = message;
  }
  return false;
}

std::string profileLabel(size_t index) {
  return "Profile " + std::to_string(index);
}

std::string gestureLabel(size_t profile, int gesture) {
  return profileLabel(profile) + " " +
         gestureName(static_cast<Gesture>(gesture));
}

bool checkProfile(const Profile& profile, size_t index, ConfigError* error) {
  if (profile.name.size() > kMaxStringBytes)
    return fail(error, ConfigError::kLimit,
                profileLabel(index) + " name is " +
                    std::to_string(profile.name.size()) +
                    " bytes; the limit is " + std::to_string(kMaxStringBytes));
  if (profile.gameMatch.size() > kMaxStringBytes)
    return fail(error, ConfigError::kLimit,
                profileLabel(index) + " Game Match is " +
                    std::to_string(profile.gameMatch.size()) +
                    " bytes; the limit is " + std::to_string(kMaxStringBytes));
  int bound = 0;
  bool hasHold = false;
  for (int g = 0; g < kGestureCount; ++g) {
    const Action& action = profile.actions[g];
    if (action.type == Action::kNone) continue;
    ++bound;
    if (action.type == Action::kHold) hasHold = true;
    if (action.type == Action::kMediaKey && !isMediaKey(action.mediaKey))
      return fail(error, ConfigError::kRule,
                  gestureLabel(index, g) + " is Media Key " +
                      std::to_string(action.mediaKey) +
                      ", which the Controller does not support");
    if (action.type != Action::kSequence) continue;

    if (profile.competitive)
      return fail(error, ConfigError::kRule,
                  gestureLabel(index, g) +
                      " is a Sequence, which a Competitive Profile may not "
                      "contain");
    if (action.steps.size() > kMaxSequenceSteps)
      return fail(error, ConfigError::kLimit,
                  gestureLabel(index, g) + " Sequence has " +
                      std::to_string(action.steps.size()) +
                      " steps; the limit is " +
                      std::to_string(kMaxSequenceSteps));
    for (size_t s = 0; s < action.steps.size(); ++s) {
      const SequenceStep& step = action.steps[s];
      if (step.type == SequenceStep::kText &&
          step.text.size() > kMaxTextStepChars)
        return fail(error, ConfigError::kLimit,
                    gestureLabel(index, g) + " step " + std::to_string(s) +
                        " has " + std::to_string(step.text.size()) +
                        " characters of text; the limit is " +
                        std::to_string(kMaxTextStepChars));
    }
  }
  if (hasHold && bound > 1)
    return fail(error, ConfigError::kRule,
                profileLabel(index) +
                    " has a Hold, so it may bind no other Gesture");
  return true;
}

// Checks the Profile count and that the Active and Default Profiles exist.
bool checkProfileIndexes(size_t count, size_t active, size_t defaultProfile,
                         ConfigError* error) {
  if (count == 0)
    return fail(error, ConfigError::kRule, "configuration has no Profiles");
  if (count > kMaxProfiles)
    return fail(error, ConfigError::kLimit,
                "configuration has " + std::to_string(count) +
                    " Profiles; the limit is " + std::to_string(kMaxProfiles));
  if (active >= count)
    return fail(error, ConfigError::kRule,
                "Active Profile " + std::to_string(active) +
                    " does not exist");
  if (defaultProfile >= count)
    return fail(error, ConfigError::kRule,
                "Default Profile " + std::to_string(defaultProfile) +
                    " does not exist");
  return true;
}

// Checks the size, magic and version.
bool checkHeader(const uint8_t* data, size_t length, ConfigError* error) {
  if (length > kMaxConfigBytes) {
    return fail(error, ConfigError::kLimit,
                "configuration is " + std::to_string(length) +
                    " bytes; the limit is " + std::to_string(kMaxConfigBytes));
  }
  if (length < kHeaderSize) {
    return fail(error, ConfigError::kFormat, "configuration is truncated");
  }
  for (size_t i = 0; i < sizeof(kMagic); ++i)
    if (data[i] != kMagic[i])
      return fail(error, ConfigError::kFormat,
                  "not a MacroPedal configuration");
  if (data[kVersionOffset] != kProtocolVersion)
    return fail(error, ConfigError::kVersion,
                "configuration is version " +
                    std::to_string(data[kVersionOffset]) +
                    "; this Controller supports version " +
                    std::to_string(kProtocolVersion));
  return true;
}

}  // namespace

const char* gestureName(Gesture gesture) {
  switch (gesture) {
    case kTap:
      return "Tap";
    case kLongPress:
      return "Long Press";
    case kDoublePress:
      return "Double Press";
    case kTriplePress:
      return "Triple Press";
    default:
      return "?";
  }
}

const char* errorCodeName(ConfigError::Code code) {
  switch (code) {
    case ConfigError::kFormat:
      return "FORMAT";
    case ConfigError::kVersion:
      return "VERSION";
    case ConfigError::kLimit:
      return "LIMIT";
    case ConfigError::kRule:
      return "RULE";
    default:
      return "NONE";
  }
}

bool SequenceStep::operator==(const SequenceStep& other) const {
  if (type != other.type) return false;
  switch (type) {
    case kShortcut:
      return shortcut == other.shortcut;
    case kText:
      return text == other.text;
    case kPause:
      return pauseMs == other.pauseMs;
  }
  return false;
}

bool Action::operator==(const Action& other) const {
  if (type != other.type) return false;
  switch (type) {
    case kNone:
      return true;
    case kShortcut:
    case kHold:
      return shortcut == other.shortcut;
    case kMediaKey:
      return mediaKey == other.mediaKey;
    case kSequence:
      return steps == other.steps;
  }
  return false;
}

bool Profile::operator==(const Profile& other) const {
  if (name != other.name || gameMatch != other.gameMatch ||
      competitive != other.competitive ||
      pauseVariation != other.pauseVariation ||
      multiPressWindowMs != other.multiPressWindowMs)
    return false;
  for (int g = 0; g < kGestureCount; ++g)
    if (actions[g] != other.actions[g]) return false;
  return true;
}

bool Settings::operator==(const Settings& other) const {
  return idleTimeoutMs == other.idleTimeoutMs &&
         profileCycleEnabled == other.profileCycleEnabled &&
         defaultProfile == other.defaultProfile;
}

bool Config::operator==(const Config& other) const {
  return profiles == other.profiles && settings == other.settings &&
         activeProfile == other.activeProfile;
}

namespace {

Action mediaKeyAction(MediaKey usage) {
  Action action;
  action.type = Action::kMediaKey;
  action.mediaKey = usage;
  return action;
}

}  // namespace

Config defaultConfig() {
  Config config;
  Profile profile;
  profile.name = "Default";
  profile.actions[kTap] = mediaKeyAction(kMediaPlayPause);
  profile.actions[kDoublePress] = mediaKeyAction(kMediaNextTrack);
  profile.actions[kLongPress] = mediaKeyAction(kMediaMute);
  config.profiles.push_back(profile);
  return config;
}

std::vector<uint8_t> encodeConfig(const Config& config) {
  std::vector<uint8_t> out;
  Writer w(out);
  for (size_t i = 0; i < sizeof(kMagic); ++i) w.u8(kMagic[i]);
  w.u8(kProtocolVersion);
  w.u8(config.activeProfile);
  w.u8(config.settings.defaultProfile);
  w.u8(config.settings.profileCycleEnabled ? kSettingsProfileCycle : 0);
  w.u32(config.settings.idleTimeoutMs);
  w.u8(clampToByte(config.profiles.size()));
  for (size_t i = 0; i < config.profiles.size() && i < 255; ++i)
    writeProfile(w, config.profiles[i]);
  return out;
}

bool checkConfig(const uint8_t* data, size_t length, ConfigError* error) {
  if (!checkHeader(data, length, error)) return false;
  const uint8_t count = data[kProfileCountOffset];
  if (!checkProfileIndexes(count, data[kActiveProfileOffset],
                           data[kDefaultProfileOffset], error))
    return false;

  Reader r(data, length, kHeaderSize);
  for (size_t i = 0; i < count; ++i) {
    Profile profile;
    if (!readProfile(r, profile))
      return fail(error, ConfigError::kFormat,
                  profileLabel(i) + " is malformed");
    if (!checkProfile(profile, i, error)) return false;
  }
  if (!r.atEnd())
    return fail(error, ConfigError::kFormat,
                "unexpected bytes after the last Profile");
  return true;
}

bool validateConfig(const Config& config, ConfigError* error) {
  // Check the model itself first, so nothing that the encoding would cut
  // short can pass, and messages give the real counts and lengths.
  if (!checkProfileIndexes(config.profiles.size(), config.activeProfile,
                           config.settings.defaultProfile, error))
    return false;
  for (size_t i = 0; i < config.profiles.size(); ++i)
    if (!checkProfile(config.profiles[i], i, error)) return false;
  const std::vector<uint8_t> blob = encodeConfig(config);
  return checkConfig(blob.data(), blob.size(), error);
}

bool decodeConfig(const uint8_t* data, size_t length, Config& out,
                  ConfigError* error) {
  if (!checkConfig(data, length, error)) return false;
  Config config;
  Reader r(data, length, kActiveProfileOffset);
  config.activeProfile = r.u8();
  config.settings.defaultProfile = r.u8();
  config.settings.profileCycleEnabled = (r.u8() & kSettingsProfileCycle) != 0;
  config.settings.idleTimeoutMs = r.u32();
  const uint8_t count = r.u8();
  config.profiles.resize(count);
  for (uint8_t i = 0; i < count; ++i) readProfile(r, config.profiles[i]);
  out = config;
  return true;
}

StoredConfig::StoredConfig(const Config& config)
    : bytes_(encodeConfig(config)) {}

bool StoredConfig::replaceWith(std::vector<uint8_t>& candidate,
                               ConfigError* error) {
  if (!checkConfig(candidate.data(), candidate.size(), error)) return false;
  bytes_.swap(candidate);
  return true;
}

uint8_t StoredConfig::profileCount() const {
  return bytes_[kProfileCountOffset];
}

uint8_t StoredConfig::activeProfile() const {
  return bytes_[kActiveProfileOffset];
}

void StoredConfig::setActiveProfile(uint8_t index) {
  bytes_[kActiveProfileOffset] = index;
}

uint32_t StoredConfig::idleTimeoutMs() const {
  Reader r(bytes_.data(), bytes_.size(), kIdleTimeoutOffset);
  return r.u32();
}

bool StoredConfig::profileCycleEnabled() const {
  return (bytes_[kSettingsFlagsOffset] & kSettingsProfileCycle) != 0;
}

Profile StoredConfig::decodeProfile(uint8_t index) const {
  Reader r(bytes_.data(), bytes_.size(), kHeaderSize);
  Profile profile;
  for (uint8_t i = 0; i <= index; ++i) readProfile(r, profile);
  return profile;
}

}  // namespace macropedal
