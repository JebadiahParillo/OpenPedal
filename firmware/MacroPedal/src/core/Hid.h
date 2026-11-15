// HID keyboard and consumer-control vocabulary shared by the Controller core
// and its board adapter.
// Portable: no Arduino or Bluefruit dependencies.
#pragma once

#include <stdint.h>

namespace macropedal {

// Bits of a HID keyboard report's modifier byte (USB HID 1.11, 8.3).
// Modifiers are always sent as this bitmask, never as key codes.
enum Modifier : uint8_t {
  kModLeftCtrl = 0x01,
  kModLeftShift = 0x02,
  kModLeftAlt = 0x04,
  kModLeftGui = 0x08,
  kModRightCtrl = 0x10,
  kModRightShift = 0x20,
  kModRightAlt = 0x40,
  kModRightGui = 0x80,
};

// HID keyboard usage IDs (HID Usage Tables, Keyboard/Keypad page 0x07).
enum KeyUsage : uint8_t {
  kKeyM = 0x10,
};

// A boot-protocol keyboard report: modifier bitmask plus up to six keys.
struct KeyboardReport {
  uint8_t modifiers;
  uint8_t keys[6];
};

// A single key plus zero or more held modifiers, sent once.
struct Shortcut {
  uint8_t modifiers;  // bitmask of Modifier
  uint8_t key;        // KeyUsage
};

// The report that presses a Shortcut's key and modifiers.
inline KeyboardReport keyDownReport(const Shortcut& shortcut) {
  KeyboardReport report = {shortcut.modifiers, {shortcut.key, 0, 0, 0, 0, 0}};
  return report;
}

// The report that releases every key and modifier.
inline KeyboardReport releaseReport() {
  KeyboardReport report = {0, {0, 0, 0, 0, 0, 0}};
  return report;
}

// The consumer-control usages a Media Key may send (HID Usage Tables,
// Consumer page 0x0C). A consumer report carries one usage; 0 releases it.
enum MediaKey : uint16_t {
  kMediaNextTrack = 0x00B5,      // Scan Next Track
  kMediaPreviousTrack = 0x00B6,  // Scan Previous Track
  kMediaPlayPause = 0x00CD,
  kMediaMute = 0x00E2,
  kMediaVolumeUp = 0x00E9,
  kMediaVolumeDown = 0x00EA,
};

// Whether usage is one of the MediaKey values above.
inline bool isMediaKey(uint16_t usage) {
  switch (usage) {
    case kMediaNextTrack:
    case kMediaPreviousTrack:
    case kMediaPlayPause:
    case kMediaMute:
    case kMediaVolumeUp:
    case kMediaVolumeDown:
      return true;
    default:
      return false;
  }
}

inline bool operator==(const Shortcut& a, const Shortcut& b) {
  return a.modifiers == b.modifiers && a.key == b.key;
}

}  // namespace macropedal
