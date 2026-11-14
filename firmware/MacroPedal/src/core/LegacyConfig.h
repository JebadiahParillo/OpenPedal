// Reads the prototype firmware's flash file ("/macro_config.txt"), which held
// a single "MODIFIER,key" line such as "CTRL+SHIFT,m".
#pragma once

#include <string>

#include "Hid.h"

namespace macropedal {

// Returns false if the text is not a legacy configuration this firmware can
// translate (unknown modifier name, or a key other than a letter or digit).
bool parseLegacyShortcut(const std::string& text, Shortcut& out);

}  // namespace macropedal
