// The Filesystem root port: the read-only file access the Steam library scan
// needs. The app implements it over the real disk (LocalFileSystem); tests
// implement it with fixture trees in memory.
//
// Paths are absolute and use '/' separators, e.g. "C:/Program Files (x86)/Steam".
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include <optional>

class FileSystem {
 public:
  struct Entry {
    QString name;      // the file or directory name, without its folder
    bool isDirectory = false;
    qint64 size = 0;   // bytes, for files
  };

  virtual ~FileSystem() = default;

  // The whole file, or nothing if it is missing or can't be read.
  virtual std::optional<QByteArray> readFile(const QString& path) const = 0;
  // A directory's entries (not "." or ".."); empty if it is missing.
  virtual QList<Entry> list(const QString& directory) const = 0;
  // Whether this directory exists.
  virtual bool isDirectory(const QString& path) const = 0;
};
