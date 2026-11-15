// The app's Filesystem root adapter over a fixture Steam tree on disk, end
// to end through the Steam library scan.
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

#include "LocalFileSystem.h"
#include "SteamLibrary.h"

class LocalFileSystemTest : public QObject {
  Q_OBJECT

 private:
  // Writes a fixture file and its folders; false if it couldn't.
  static bool write(const QString& path, const QByteArray& contents) {
    QFile file(path);
    return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly) &&
           file.write(contents) == contents.size();
  }

 private slots:
  void scansASteamTreeOnDisk() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString steam = dir.filePath("Steam");
    const QString library = dir.filePath("Second Library");
    QByteArray libraryPath = QDir::toNativeSeparators(library).toUtf8();
    libraryPath.replace("\\", "\\\\");
    QVERIFY(write(steam + "/steamapps/libraryfolders.vdf",
          "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + libraryPath +
              "\"\n\t}\n}\n"));
    QVERIFY(write(library + "/steamapps/appmanifest_945360.acf",
          "\"AppState\"\n{\n\t\"appid\"\t\t\"945360\"\n\t\"name\"\t\t\"Among Us\"\n"
          "\t\"installdir\"\t\t\"Among Us\"\n}\n"));
    QVERIFY(write(library + "/steamapps/common/Among Us/Among Us.exe", QByteArray(2000, 'x')));
    QVERIFY(write(library + "/steamapps/common/Among Us/UnityCrashHandler64.exe", "x"));
    QVERIFY(write(library + "/steamapps/common/Among Us/Tools/Small.exe", QByteArray(10, 'x')));

    const SteamScan scan = scanSteam(LocalFileSystem(), steam);

    QCOMPARE(scan.problems, QStringList());
    QCOMPARE(scan.games.size(), 1);
    QCOMPARE(scan.games[0].name, QString("Among Us"));
    QCOMPARE(scan.games[0].executables, (QStringList{"Among Us.exe", "Small.exe"}));
  }
};

QTEST_GUILESS_MAIN(LocalFileSystemTest)
#include "tst_localfilesystem.moc"
