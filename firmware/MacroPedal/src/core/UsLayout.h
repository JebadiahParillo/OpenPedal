// Typed text for Sequences assumes a US keyboard layout: each character is
// sent as the key (and Shift) that produces it on a US layout. On a computer
// set to another layout some characters come out differently.
// Portable C++11: no Arduino dependencies.
#pragma once

#include "Hid.h"

namespace macropedal {

// The Shortcut that types c on a US layout: printable ASCII, plus '\n'
// (Enter) and '\t' (Tab). Returns false for any other character, which a
// Sequence skips.
bool usLayoutKey(char c, Shortcut& out);

}  // namespace macropedal
