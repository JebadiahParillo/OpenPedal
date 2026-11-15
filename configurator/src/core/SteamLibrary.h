// The Steam library scan: finds the installed Steam games and the
// executables each one may run as, so a Profile's Game Match can be picked
// rather than typed. Reads only files, through the Filesystem root port.
#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include "FileSystem.h"

struct SteamGame {
  QString appId;
  QString name;
  // The executable file names this game may run as (no folders), best
  // guess first. See scanSteam() for how they are found and ranked.
  QStringList executables;
};

struct SteamScan {
  // Installed games that have at least one executable, sorted by name.
  QList<SteamGame> games;
  // What could not be read, in words for people (e.g. a broken manifest).
  QStringList problems;
};

// Scans the Steam installation at steamRoot (e.g. "C:/Program Files (x86)/Steam").
SteamScan scanSteam(const FileSystem& files, const QString& steamRoot);
