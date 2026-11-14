#include "LegacyConfig.h"

namespace macropedal {

namespace {

std::string trimmed(const std::string& text) {
  const char* whitespace = " \t\r\n";
  const size_t first = text.find_first_not_of(whitespace);
  if (first == std::string::npos) return std::string();
  const size_t last = text.find_last_not_of(whitespace);
  return text.substr(first, last - first + 1);
}

// "NONE", or any of CTRL, SHIFT and ALT joined with '+', as the prototype's
// configurator wrote them.
bool modifiersFor(const std::string& names, uint8_t& out) {
  if (names == "NONE") {
    out = 0;
    return true;
  }
  uint8_t modifiers = 0;
  size_t start = 0;
  while (true) {
    const size_t plus = names.find('+', start);
    const std::string name = names.substr(
        start, plus == std::string::npos ? std::string::npos : plus - start);
    if (name == "CTRL") modifiers |= kModLeftCtrl;
    else if (name == "SHIFT") modifiers |= kModLeftShift;
    else if (name == "ALT") modifiers |= kModLeftAlt;
    else return false;
    if (plus == std::string::npos) break;
    start = plus + 1;
  }
  out = modifiers;
  return true;
}

}  // namespace

bool parseLegacyShortcut(const std::string& text, Shortcut& out) {
  const std::string line = trimmed(text);
  const size_t comma = line.find(',');
  if (comma == std::string::npos || comma + 2 != line.size()) return false;

  uint8_t modifiers = 0;
  if (!modifiersFor(line.substr(0, comma), modifiers)) return false;

  // HID usages: a-z are 0x04-0x1D, 1-9 are 0x1E-0x26, 0 is 0x27.
  const char c = line[comma + 1];
  uint8_t key = 0;
  if (c >= 'a' && c <= 'z') {
    key = static_cast<uint8_t>(0x04 + (c - 'a'));
  } else if (c >= 'A' && c <= 'Z') {
    // The prototype typed an upper-case key with Shift held.
    key = static_cast<uint8_t>(0x04 + (c - 'A'));
    modifiers |= kModLeftShift;
  } else if (c >= '1' && c <= '9') {
    key = static_cast<uint8_t>(0x1E + (c - '1'));
  } else if (c == '0') {
    key = 0x27;
  } else {
    return false;
  }
  out.modifiers = modifiers;
  out.key = key;
  return true;
}

}  // namespace macropedal
