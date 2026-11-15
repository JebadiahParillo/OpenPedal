// The installed games the game picker offers: runs the core's Steam library
// scan on the real disk, off the UI thread, and hands QML the result.
#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include "SteamLibrary.h"

class GameLibrary : public QObject {
  Q_OBJECT
  QML_ELEMENT
  QML_UNCREATABLE("Created by the app")
  // The Steam games, as {name, appId, executables} maps sorted by name; each
  // game's executables are file names, best guess first.
  Q_PROPERTY(QVariantList games READ games NOTIFY gamesChanged)
  // What the last scan could not read, in words for people.
  Q_PROPERTY(QStringList problems READ problems NOTIFY gamesChanged)
  Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)

 public:
  explicit GameLibrary(QObject* parent = nullptr);
  ~GameLibrary() override;

  QVariantList games() const { return games_; }
  QStringList problems() const { return problems_; }
  bool scanning() const { return watcher_.isRunning(); }

  // Scans the Steam libraries again (unless a scan is already running).
  Q_INVOKABLE void refresh();
  // A local file URL (from Browse for .exe) as a path.
  Q_INVOKABLE static QString localPath(const QUrl& url) { return url.toLocalFile(); }

 signals:
  void gamesChanged();
  void scanningChanged();

 private:
  void onScanned();

  QFutureWatcher<SteamScan> watcher_;
  QVariantList games_;
  QStringList problems_;
};
