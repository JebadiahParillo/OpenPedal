#include "LocalFileSystem.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace {
// Steam's files are small; anything bigger isn't one of them.
const qint64 kMaxFileBytes = 16 * 1024 * 1024;
}  // namespace

std::optional<QByteArray> LocalFileSystem::readFile(const QString& path) const {
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly) || file.size() > kMaxFileBytes) return std::nullopt;
  return file.readAll();
}

QList<FileSystem::Entry> LocalFileSystem::list(const QString& directory) const {
  QList<Entry> entries;
  // No symbolic links or junctions, so a link loop can't trap the scan.
  const QFileInfoList infos = QDir(directory).entryInfoList(
      QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::NoSymLinks);
  for (const QFileInfo& info : infos)
    entries.append({info.fileName(), info.isDir(), info.isDir() ? 0 : info.size()});
  return entries;
}

bool LocalFileSystem::isDirectory(const QString& path) const {
  return QFileInfo(path).isDir();
}
