#include "GameLibrary.h"

#include <QSettings>
#include <QVariantMap>
#include <QtConcurrent/QtConcurrentRun>

#include "LocalFileSystem.h"

namespace {

// Where Steam is installed: Steam records it in the registry; otherwise
// its default folder.
QString steamRoot() {
  const QSettings steam(QStringLiteral("HKEY_CURRENT_USER\\Software\\Valve\\Steam"),
                        QSettings::NativeFormat);
  const QString path = steam.value(QStringLiteral("SteamPath")).toString();
  return path.isEmpty() ? QStringLiteral("C:/Program Files (x86)/Steam") : path;
}

SteamScan scanThisComputer() {
  const LocalFileSystem files;
  return scanSteam(files, steamRoot());
}

}  // namespace

GameLibrary::GameLibrary(QObject* parent) : QObject(parent) {
  connect(&watcher_, &QFutureWatcher<SteamScan>::finished, this, &GameLibrary::onScanned);
}

// A scan still running finishes before the app exits; it only reads files.
GameLibrary::~GameLibrary() { watcher_.waitForFinished(); }

void GameLibrary::refresh() {
  if (watcher_.isRunning()) return;
  watcher_.setFuture(QtConcurrent::run(scanThisComputer));
  emit scanningChanged();
}

void GameLibrary::onScanned() {
  const SteamScan scan = watcher_.result();
  games_.clear();
  for (const SteamGame& game : scan.games)
    games_.append(QVariantMap{{QStringLiteral("name"), game.name},
                              {QStringLiteral("appId"), game.appId},
                              {QStringLiteral("executables"), game.executables}});
  problems_ = scan.problems;
  emit gamesChanged();
  emit scanningChanged();
}
