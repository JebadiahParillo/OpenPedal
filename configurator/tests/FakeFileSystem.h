// An in-memory Filesystem root for fixture Steam directory trees. Paths are
// case-insensitive, like on Windows.
#pragma once

#include <QMap>

#include "FileSystem.h"

class FakeFileSystem : public FileSystem {
 public:
  // Adds a file with these contents; its folders appear automatically.
  void addFile(const QString& path, const QByteArray& contents) {
    files_[key(path)] = {path, contents, contents.size()};
  }
  // Adds a file of this size, for executables whose contents don't matter.
  void addFile(const QString& path, qint64 size) {
    files_[key(path)] = {path, {}, size};
  }
  void addDirectory(const QString& path) { directories_[key(path)] = path; }

  std::optional<QByteArray> readFile(const QString& path) const override {
    const auto it = files_.constFind(key(path));
    if (it == files_.constEnd()) return std::nullopt;
    return it->contents;
  }

  QList<Entry> list(const QString& directory) const override {
    const QString prefix = key(directory) + '/';
    QMap<QString, Entry> entries;  // by lower-case name
    auto add = [&](const QString& path, bool isFile, qint64 size) {
      if (!key(path).startsWith(prefix)) return;
      const QString rest = path.mid(prefix.size());
      const qsizetype slash = rest.indexOf('/');
      const QString name = slash < 0 ? rest : rest.left(slash);
      entries.insert(name.toLower(),
                     {name, !(isFile && slash < 0), slash < 0 ? size : 0});
    };
    for (const File& file : files_) add(file.path, true, file.size);
    for (const QString& path : directories_) add(path, false, 0);
    return entries.values();
  }

  bool isDirectory(const QString& path) const override {
    const QString prefix = key(path) + '/';
    if (directories_.contains(key(path))) return true;
    for (auto it = files_.keyBegin(); it != files_.keyEnd(); ++it)
      if (it->startsWith(prefix)) return true;
    for (auto it = directories_.keyBegin(); it != directories_.keyEnd(); ++it)
      if (it->startsWith(prefix)) return true;
    return false;
  }

 private:
  struct File {
    QString path;
    QByteArray contents;
    qint64 size = 0;
  };
  static QString key(const QString& path) { return path.toLower(); }

  QMap<QString, File> files_;
  QMap<QString, QString> directories_;
};
