// Versions the Controller reports to the Configurator.
#pragma once

#include <stdint.h>

namespace macropedal {

// Version of the configuration command protocol and of the configuration
// document format. Bump it whenever either changes incompatibly.
const uint8_t kProtocolVersion = 1;

// Firmware release version (semantic versioning).
const char* const kFirmwareVersion = "0.2.0";

}  // namespace macropedal
