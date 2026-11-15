// The Filesystem root over the real disk, read-only, with Qt's file APIs.
#pragma once

#include "FileSystem.h"

class LocalFileSystem : public FileSystem {
 public:
  std::optional<QByteArray> readFile(const QString& path) const override;
  QList<Entry> list(const QString& directory) const override;
  bool isDirectory(const QString& path) const override;
};
