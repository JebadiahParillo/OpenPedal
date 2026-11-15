#include "UsLayout.h"

namespace macropedal {

namespace {

const uint8_t kShifted = 0x80;  // the character is typed with Shift
const uint8_t S = kShifted;     // short, to keep the table readable

// HID usage for each printable ASCII character from ' ' (0x20) to '~'
// (0x7E), with S set when it is typed with Shift on a US layout.
const uint8_t kPrintable[] = {
    0x2C,     0x1E | S, 0x34 | S, 0x20 | S,  // space ! " #
    0x21 | S, 0x22 | S, 0x24 | S, 0x34,      // $ % & '
    0x26 | S, 0x27 | S, 0x25 | S, 0x2E | S,  // ( ) * +
    0x36,     0x2D,     0x37,     0x38,      // , - . /
    0x27,     0x1E,     0x1F,     0x20,      // 0 1 2 3
    0x21,     0x22,     0x23,     0x24,      // 4 5 6 7
    0x25,     0x26,     0x33 | S, 0x33,      // 8 9 : ;
    0x36 | S, 0x2E,     0x37 | S, 0x38 | S,  // < = > ?
    0x1F | S,                                // @
    // A-Z
    0x04 | S, 0x05 | S, 0x06 | S, 0x07 | S, 0x08 | S, 0x09 | S, 0x0A | S,
    0x0B | S, 0x0C | S, 0x0D | S, 0x0E | S, 0x0F | S, 0x10 | S, 0x11 | S,
    0x12 | S, 0x13 | S, 0x14 | S, 0x15 | S, 0x16 | S, 0x17 | S, 0x18 | S,
    0x19 | S, 0x1A | S, 0x1B | S, 0x1C | S, 0x1D | S,
    0x2F,     0x31,     0x30,     0x23 | S,  // [ \ ] ^
    0x2D | S, 0x35,                          // _ `
    // a-z
    0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B,
    0x1C, 0x1D,
    0x2F | S, 0x31 | S, 0x30 | S, 0x35 | S,  // { | } ~
};

static_assert(sizeof(kPrintable) == 0x7F - 0x20,
              "one entry per printable ASCII character");

const uint8_t kUsageEnter = 0x28;
const uint8_t kUsageTab = 0x2B;

}  // namespace

bool usLayoutKey(char c, Shortcut& out) {
  const unsigned char u = static_cast<unsigned char>(c);
  out.modifiers = 0;
  if (u == '\n') {
    out.key = kUsageEnter;
    return true;
  }
  if (u == '\t') {
    out.key = kUsageTab;
    return true;
  }
  if (u < 0x20 || u > 0x7E) return false;
  const uint8_t entry = kPrintable[u - 0x20];
  out.key = static_cast<uint8_t>(entry & ~kShifted);
  if (entry & kShifted) out.modifiers = kModLeftShift;
  return true;
}

}  // namespace macropedal
