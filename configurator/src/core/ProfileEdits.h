// Adding, removing and reordering Profiles in an edited configuration.
//
// The Active and Default Profiles are stored as indexes, so each operation
// moves them with the Profile they name. The edits also track where each
// Profile sits on the Controller (its origin) until they are saved: the
// Controller still reports and switches Profiles by its own indexes.
#pragma once

#include <vector>

#include "Config.h"

struct EditedProfiles {
  macropedal::Config config;
  // origin[i]: the Controller's index for Profile i, or -1 for one added
  // since the configuration was read.
  std::vector<int> origin;

  // Edits nothing yet: each Profile is where the Controller has it.
  static EditedProfiles asRead(const macropedal::Config& config);

  // Inserts profile at index (0 to the Profile count).
  void insert(int index, const macropedal::Profile& profile);
  // Removes a Profile. If it was the Default Profile, the first remaining
  // one becomes the default; if it was the Active Profile, the Default
  // Profile becomes active.
  void remove(int index);
  // Moves a Profile so it ends up at index to.
  void move(int from, int to);

  // Where the Profile at the Controller's index now sits, or -1 if it was
  // removed.
  int editedIndexOf(int controllerIndex) const;
};
