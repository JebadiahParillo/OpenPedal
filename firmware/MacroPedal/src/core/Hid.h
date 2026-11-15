// HID keyboard vocabulary shared by the Controller core and its board adapter.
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

inline bool operator==(const Shortcut& a, const Shortcut& b) {
  return a.modifiers == b.modifiers && a.key == b.key;
}

}  // namespace macropedal
