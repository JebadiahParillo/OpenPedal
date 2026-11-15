#include "ProfileEdits.h"

#include <algorithm>

using namespace macropedal;

EditedProfiles EditedProfiles::asRead(const Config& config) {
  EditedProfiles edits;
  edits.config = config;
  for (size_t i = 0; i < config.profiles.size(); ++i)
    edits.origin.push_back(static_cast<int>(i));
  return edits;
}

void EditedProfiles::insert(int index, const Profile& profile) {
  config.profiles.insert(config.profiles.begin() + index, profile);
  origin.insert(origin.begin() + index, -1);
  for (uint8_t* named : {&config.activeProfile, &config.settings.defaultProfile})
    if (*named >= index) ++*named;
}

void EditedProfiles::remove(int index) {
  config.profiles.erase(config.profiles.begin() + index);
  origin.erase(origin.begin() + index);
  uint8_t& defaultProfile = config.settings.defaultProfile;
  uint8_t& active = config.activeProfile;
  if (defaultProfile == index) defaultProfile = 0;
  else if (defaultProfile > index) --defaultProfile;
  if (active == index) active = defaultProfile;
  else if (active > index) --active;
}

void EditedProfiles::move(int from, int to) {
  const auto first = config.profiles.begin();
  const auto firstOrigin = origin.begin();
  if (from < to) {
    std::rotate(first + from, first + from + 1, first + to + 1);
    std::rotate(firstOrigin + from, firstOrigin + from + 1, firstOrigin + to + 1);
  } else {
    std::rotate(first + to, first + from, first + from + 1);
    std::rotate(firstOrigin + to, firstOrigin + from, firstOrigin + from + 1);
  }
  for (uint8_t* named : {&config.activeProfile, &config.settings.defaultProfile}) {
    const int i = *named;
    if (i == from) *named = static_cast<uint8_t>(to);
    else if (from < to && i > from && i <= to) --*named;
    else if (from > to && i >= to && i < from) ++*named;
  }
}

int EditedProfiles::editedIndexOf(int controllerIndex) const {
  const auto found = std::find(origin.begin(), origin.end(), controllerIndex);
  return found == origin.end() ? -1 : static_cast<int>(found - origin.begin());
}
