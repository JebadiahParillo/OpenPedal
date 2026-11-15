#include "GameMatch.h"

int resolveProfile(const macropedal::Config& config, const QString& executable) {
  if (!executable.isEmpty()) {
    for (size_t i = 0; i < config.profiles.size(); ++i) {
      const QString match = QString::fromStdString(config.profiles[i].gameMatch);
      if (match.compare(executable, Qt::CaseInsensitive) == 0) return static_cast<int>(i);
    }
  }
  return config.settings.defaultProfile;
}
