// Game Match resolution: which Profile goes with the program in front.
#pragma once

#include <QString>

#include "Config.h"

// The first Profile whose Game Match is this executable name, ignoring
// letter case (Windows file names ignore it too); otherwise the Default
// Profile. An empty name or Game Match matches nothing.
int resolveProfile(const macropedal::Config& config, const QString& executable);
