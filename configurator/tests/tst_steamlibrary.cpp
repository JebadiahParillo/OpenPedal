// The Steam library scan against fixture Steam directory trees.
#include <QTest>

#include "FakeFileSystem.h"
#include "SteamLibrary.h"

namespace {

const QString kSteam = QStringLiteral("C:/Program Files (x86)/Steam");

QByteArray manifest(const QByteArray& appId, const QByteArray& name,
                    const QByteArray& installDir) {
  return "\"AppState\"\n{\n"
         "\t\"appid\"\t\t\"" + appId + "\"\n"
         "\t\"universe\"\t\t\"1\"\n"
         "\t\"name\"\t\t\"" + name + "\"\n"
         "\t\"StateFlags\"\t\t\"4\"\n"
         "\t\"installdir\"\t\t\"" + installDir + "\"\n"
         "}\n";
}

// Installs a game into a library: its manifest and one executable.
void install(FakeFileSystem& fs, const QString& library, const QByteArray& appId,
             const QByteArray& name, const QByteArray& installDir,
             const QString& exe, qint64 size = 1000) {
  fs.addFile(library + "/steamapps/appmanifest_" + appId + ".acf",
             manifest(appId, name, installDir));
  fs.addFile(library + "/steamapps/common/" + installDir + '/' + exe, size);
}

// libraryfolders.vdf as current Steam writes it: one block per library.
QByteArray libraryFolders(const QStringList& paths) {
  QByteArray text = "\"libraryfolders\"\n{\n";
  for (int i = 0; i < paths.size(); ++i) {
    QByteArray path = paths[i].toUtf8();
    path.replace('/', "\\\\");  // C:\\Games, escaped as Steam does
    text += "\t\"" + QByteArray::number(i) + "\"\n\t{\n"
            "\t\t\"path\"\t\t\"" + path + "\"\n"
            "\t\t\"label\"\t\t\"\"\n"
            "\t\t\"apps\"\n\t\t{\n\t\t}\n\t}\n";
  }
  return text + "}\n";
}

QStringList names(const SteamScan& scan) {
  QStringList result;
  for (const SteamGame& game : scan.games) result.append(game.name);
  return result;
}

}  // namespace

class SteamLibraryTest : public QObject {
  Q_OBJECT

 private slots:
  void findsAGameInTheSteamFolder() {
    FakeFileSystem fs;
    install(fs, kSteam, "1363080", "Manor Lords", "Manor Lords", "ManorLords.exe");

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(scan.games.size(), 1);
    QCOMPARE(scan.games[0].appId, QString("1363080"));
    QCOMPARE(scan.games[0].name, QString("Manor Lords"));
    QCOMPARE(scan.games[0].executables, QStringList{"ManorLords.exe"});
    QCOMPARE(scan.problems, QStringList());
  }

  void findsGamesInEveryLibraryFolderSortedByName() {
    FakeFileSystem fs;
    fs.addFile(kSteam + "/steamapps/libraryfolders.vdf",
               libraryFolders({kSteam, "E:/SteamLibrary", "F:/Games/Steam"}));
    install(fs, kSteam, "730", "Counter-Strike 2", "Counter-Strike Global Offensive",
            "game/bin/win64/cs2.exe");
    install(fs, "E:/SteamLibrary", "945360", "Among Us", "Among Us", "Among Us.exe");
    install(fs, "F:/Games/Steam", "252950", "Rocket League", "rocketleague",
            "Binaries/Win64/RocketLeague.exe");

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(names(scan), (QStringList{"Among Us", "Counter-Strike 2", "Rocket League"}));
    QCOMPARE(scan.problems, QStringList());
  }

  // Steam before mid-2021 listed extra libraries as plain strings, and not
  // the Steam folder itself.
  void readsTheOlderLibraryFolderFormat() {
    FakeFileSystem fs;
    fs.addFile(kSteam + "/steamapps/libraryfolders.vdf",
               "\"LibraryFolders\"\n{\n"
               "\t\"TimeNextStatsReport\"\t\t\"1623456789\"\n"
               "\t\"ContentStatsID\"\t\t\"-123456789\"\n"
               "\t\"1\"\t\t\"D:\\\\SteamLibrary\"\n"
               "}\n");
    install(fs, kSteam, "945360", "Among Us", "Among Us", "Among Us.exe");
    install(fs, "D:/SteamLibrary", "960090", "Bloons TD 6", "BloonsTD6", "BloonsTD6.exe");

    QCOMPARE(names(scanSteam(fs, kSteam)), (QStringList{"Among Us", "Bloons TD 6"}));
  }

  // The same folder listed twice, spelled differently, is scanned once.
  void scansEachLibraryFolderOnce() {
    FakeFileSystem fs;
    fs.addFile(kSteam + "/steamapps/libraryfolders.vdf",
               libraryFolders({"c:/program files (x86)/steam/", "E:/SteamLibrary",
                               "e:/steamlibrary"}));
    install(fs, kSteam, "945360", "Among Us", "Among Us", "Among Us.exe");
    install(fs, "E:/SteamLibrary", "960090", "Bloons TD 6", "BloonsTD6", "BloonsTD6.exe");

    QCOMPARE(names(scanSteam(fs, kSteam)), (QStringList{"Among Us", "Bloons TD 6"}));
  }

  void skipsAndReportsAManifestItCannotUse_data() {
    QTest::addColumn<QByteArray>("contents");
    QTest::newRow("empty") << QByteArray();
    QTest::newRow("unterminated string")
        << QByteArray("\"AppState\"\n{\n\t\"appid\"\t\t\"42\n");
    QTest::newRow("missing closing brace")
        << QByteArray("\"AppState\"\n{\n\t\"appid\"\t\t\"42\"\n\t\"installdir\"\t\t\"Odd\"\n");
    QTest::newRow("stray closing brace") << QByteArray("\"AppState\"\n{\n}\n}\n");
    QTest::newRow("key without a value") << QByteArray("\"AppState\"\n");
    QTest::newRow("not an app manifest") << QByteArray("\"Something\"\n{\n}\n");
    QTest::newRow("no install folder")
        << QByteArray("\"AppState\"\n{\n\t\"appid\"\t\t\"42\"\n\t\"name\"\t\t\"Odd\"\n}\n");
    QTest::newRow("install folder is a block")
        << QByteArray("\"AppState\"\n{\n\t\"appid\"\t\t\"42\"\n\t\"installdir\"\n\t{\n\t}\n}\n");
    QTest::newRow("install folder escapes the library")
        << QByteArray("\"AppState\"\n{\n\t\"appid\"\t\t\"42\"\n"
                      "\t\"installdir\"\t\t\"..\\\\..\\\\Windows\"\n}\n");
  }

  void skipsAndReportsAManifestItCannotUse() {
    QFETCH(QByteArray, contents);
    FakeFileSystem fs;
    install(fs, kSteam, "945360", "Among Us", "Among Us", "Among Us.exe");
    fs.addFile(kSteam + "/steamapps/appmanifest_42.acf", contents);
    fs.addFile(kSteam + "/steamapps/common/Odd/Odd.exe", 1000);
    fs.addFile("C:/Windows/explorer.exe", 1000);

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(names(scan), QStringList{"Among Us"});
    QCOMPARE(scan.problems.size(), 1);
    QVERIFY2(scan.problems[0].contains("appmanifest_42.acf"), qPrintable(scan.problems[0]));
  }

  // Comments, unquoted tokens, escapes, any key case and unknown keys are fine.
  void readsManifestsWrittenLoosely() {
    FakeFileSystem fs;
    fs.addFile(kSteam + "/steamapps/appmanifest_7.acf",
               "// written by hand\n"
               "AppState {\n"
               "  AppID 7  // trailing comment\n"
               "  NAME \"The \\\"Quoted\\\" Game\"\n"
               "  InstallDir Quoted\n"
               "  UserConfig { language english }\n"
               "}\n");
    fs.addFile(kSteam + "/steamapps/common/Quoted/Quoted.exe", 1000);

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(scan.problems, QStringList());
    QCOMPARE(names(scan), QStringList{"The \"Quoted\" Game"});
    QCOMPARE(scan.games[0].appId, QString("7"));
  }

  // Other files in steamapps are not manifests.
  void ignoresFilesThatAreNotManifests() {
    FakeFileSystem fs;
    install(fs, kSteam, "945360", "Among Us", "Among Us", "Among Us.exe");
    fs.addFile(kSteam + "/steamapps/appmanifest_945360.acf.bak", QByteArray("junk"));
    fs.addFile(kSteam + "/steamapps/libraryfolders.vdf", libraryFolders({kSteam}));
    fs.addFile(kSteam + "/steamapps/workshop/appworkshop_945360.acf", QByteArray("junk"));
    fs.addDirectory(kSteam + "/steamapps/appmanifest_1.acf");

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(names(scan), QStringList{"Among Us"});
    QCOMPARE(scan.problems, QStringList());
  }

  // Windows file names ignore case.
  void readsManifestsWhateverTheirNamesCase() {
    FakeFileSystem fs;
    fs.addFile(kSteam + "/steamapps/AppManifest_7.ACF", manifest("7", "Upper Case", "Upper"));
    fs.addFile(kSteam + "/steamapps/common/Upper/Upper.exe", 1000);

    QCOMPARE(names(scanSteam(fs, kSteam)), QStringList{"Upper Case"});
  }

  // Steam can leave a manifest behind while a game is (un)installing.
  void skipsAGameWhoseInstallFolderIsMissing() {
    FakeFileSystem fs;
    install(fs, kSteam, "945360", "Among Us", "Among Us", "Among Us.exe");
    fs.addFile(kSteam + "/steamapps/appmanifest_42.acf", manifest("42", "Gone", "Gone"));

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(names(scan), QStringList{"Among Us"});
    QCOMPARE(scan.problems, QStringList());
  }

  // The same game in two libraries (a copy left behind) is listed once.
  void listsAGameInTwoLibrariesOnce() {
    FakeFileSystem fs;
    fs.addFile(kSteam + "/steamapps/libraryfolders.vdf",
               libraryFolders({kSteam, "E:/SteamLibrary"}));
    install(fs, kSteam, "945360", "Among Us", "Among Us", "Among Us.exe");
    install(fs, "E:/SteamLibrary", "945360", "Among Us", "Among Us", "Among Us.exe");

    QCOMPARE(names(scanSteam(fs, kSteam)), QStringList{"Among Us"});
  }

  // A library on a drive that isn't plugged in is reported, not fatal.
  void reportsALibraryFolderThatIsMissing() {
    FakeFileSystem fs;
    fs.addFile(kSteam + "/steamapps/libraryfolders.vdf",
               libraryFolders({kSteam, "G:/SteamLibrary"}));
    install(fs, kSteam, "945360", "Among Us", "Among Us", "Among Us.exe");

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(names(scan), QStringList{"Among Us"});
    QCOMPARE(scan.problems.size(), 1);
    QVERIFY2(scan.problems[0].contains("G:/SteamLibrary"), qPrintable(scan.problems[0]));
  }

  void reportsAMalformedLibraryFolderList() {
    FakeFileSystem fs;
    fs.addFile(kSteam + "/steamapps/libraryfolders.vdf", "\"libraryfolders\"\n{\n");
    install(fs, kSteam, "945360", "Among Us", "Among Us", "Among Us.exe");

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(names(scan), QStringList{"Among Us"});  // the Steam folder still counts
    QCOMPARE(scan.problems.size(), 1);
    QVERIFY2(scan.problems[0].contains("libraryfolders.vdf"), qPrintable(scan.problems[0]));
  }

  // Each row is a game as it is really laid out: its name, its install
  // folder and the files in it ("<bytes> <path>"); then the executables the
  // picker should offer, best guess first (the one running while the game
  // is played).
  void ranksTheExecutableTheGameRunsAsFirst_data() {
    QTest::addColumn<QByteArray>("name");
    QTest::addColumn<QByteArray>("installDir");
    QTest::addColumn<QStringList>("files");
    QTest::addColumn<QStringList>("expected");
    // Unreal Engine: a small bootstrap at the top starts the Shipping build.
    QTest::newRow("Unreal Engine")
        << QByteArray("Manor Lords") << QByteArray("Manor Lords")
        << QStringList{"323584 ManorLords.exe",
                       "161622016 ManorLords/Binaries/Win64/ManorLords-Win64-Shipping.exe",
                       "26856208 Engine/Binaries/Win64/CrashReportClient.exe",
                       "4873112 Engine/Binaries/Win64/EpicWebHelper.exe"}
        << QStringList{"ManorLords-Win64-Shipping.exe", "ManorLords.exe"};
    QTest::newRow("Unreal Engine with a launcher and a setup")
        << QByteArray("WARDOGS") << QByteArray("Wardogs")
        << QStringList{"228536216 Wardogs/Binaries/Win64/WardogsClient-Win64-Shipping.exe",
                       "3847296 Elytra/Elytra-Setup.exe",
                       "1339288 WardogsLauncher-Shipping.exe"}
        << QStringList{"WardogsClient-Win64-Shipping.exe", "WardogsLauncher-Shipping.exe"};
    QTest::newRow("Unreal Engine with a shorter name than the game")
        << QByteArray("Marvel Rivals") << QByteArray("MarvelRivals")
        << QStringList{"500000 Marvel.exe",
                       "200000000 Marvel/Binaries/Win64/Marvel-Win64-Shipping.exe",
                       "9000000 Marvel/Binaries/Win64/CapturePro.exe"}
        << QStringList{"Marvel-Win64-Shipping.exe", "Marvel.exe", "CapturePro.exe"};
    QTest::newRow("Unity")
        << QByteArray("Among Us") << QByteArray("Among Us")
        << QStringList{"1184960 UnityCrashHandler64.exe", "666624 Among Us.exe",
                       "626688 crashpad_handler.exe", "1000 MonoBleedingEdge/x.dll"}
        << QStringList{"Among Us.exe"};
    // A bigger developer tool beside the game; the game is named by initials.
    QTest::newRow("Source 2")
        << QByteArray("Counter-Strike 2") << QByteArray("Counter-Strike Global Offensive")
        << QStringList{"5104280 game/bin/win64/vconsole2.exe",
                       "2968216 game/bin/win64/cs2.exe",
                       "1728360 game/csgo/bin/legacy/csgo_legacy_app.exe"}
        << QStringList{"cs2.exe", "csgo_legacy_app.exe", "vconsole2.exe"};
    // Source: SDK tools, all bigger than the game.
    QTest::newRow("Source")
        << QByteArray("Half-Life 2: Lost Coast") << QByteArray("Half-Life 2")
        << QStringList{"104288 hl2.exe", "2000000 bin/hammer.exe",
                       "900000 bin/studiomdl.exe", "800000 bin/vrad.exe"}
        << QStringList{"hl2.exe", "hammer.exe", "studiomdl.exe", "vrad.exe"};
    QTest::newRow("named like the game, with a mod build beside it")
        << QByteArray("ICBM: Escalation") << QByteArray("ICBM Escalation")
        << QStringList{"14215064 ICBM_MOD.exe", "13653336 ICBM.exe", "985264 Launcher.exe"}
        << QStringList{"ICBM.exe", "ICBM_MOD.exe", "Launcher.exe"};
    QTest::newRow("several builds named like the game")
        << QByteArray("DOOM Eternal") << QByteArray("DOOMEternal")
        << QStringList{"500000000 DOOMSandBox64vk.exe", "400000000 DOOMEternalx64vk.exe",
                       "1000000 idTechLauncher.exe"}
        << QStringList{"DOOMEternalx64vk.exe", "DOOMSandBox64vk.exe", "idTechLauncher.exe"};
    QTest::newRow("a launcher named like the game")
        << QByteArray("Foo") << QByteArray("Foo")
        << QStringList{"1000000 FooLauncher.exe", "9000 Binaries/Game-Win64-Shipping.exe"}
        << QStringList{"Game-Win64-Shipping.exe", "FooLauncher.exe"};
    QTest::newRow("anti-cheat bootstrap")
        << QByteArray("Rocket League") << QByteArray("rocketleague")
        << QStringList{"39729664 Binaries/Win64/RocketLeague.exe",
                       "3975920 Binaries/Win64/RocketLeague_EAC.exe",
                       "959216 Binaries/Win64/EasyAntiCheat/EasyAntiCheat_EOS_Setup.exe",
                       "79184 Binaries/Win64/Launcher.exe",
                       "2000000 start_protected_game.exe",
                       "1000000 BattlEye/BEService_x64.exe",
                       "1000000 EAAntiCheat.GameServiceLauncher.exe"}
        << QStringList{"RocketLeague.exe", "Launcher.exe"};
    QTest::newRow("installers and redistributables")
        << QByteArray("Sid Meier's Civilization VI") << QByteArray("Sid Meier's Civilization VI")
        << QStringList{"21160312 Base/Binaries/Win64Steam/CivilizationVI.exe",
                       "14572000 LaunchPad/vc_redist.x64.exe",
                       "2477152 Base/Binaries/Win64Steam/FiraxisBugReporter.exe",
                       "2019136 LaunchPad/LaunchPad.exe",
                       "90000000 _CommonRedist/DotNet/4.8/ndp48-x86-x64-allos-enu.exe",
                       "90000000 __Installer/directx/redist/DXSETUP.exe",
                       "700000 unins000.exe"}
        << QStringList{"CivilizationVI.exe", "LaunchPad.exe"};
    // Words that mark helper programs don't count when the game is named so.
    QTest::newRow("a game named like a helper")
        << QByteArray("Crash Team Rumble") << QByteArray("Crash Team Rumble")
        << QStringList{"700000 CrashTeamRumble.exe", "1500000 UnityCrashHandler64.exe",
                       "900000 ServerBrowser.exe"}
        << QStringList{"CrashTeamRumble.exe", "UnityCrashHandler64.exe", "ServerBrowser.exe"};
    QTest::newRow("a game named like a side program")
        << QByteArray("Server Simulator") << QByteArray("ServerSim")
        << QStringList{"700000 ServerSim.exe", "900000 Launcher.exe"}
        << QStringList{"ServerSim.exe", "Launcher.exe"};
    QTest::newRow("same name in two folders")
        << QByteArray("Game") << QByteArray("Game")
        << QStringList{"2000 Game.exe", "3000 bin/game.exe"}
        << QStringList{"game.exe"};
    QTest::newRow("too deep to search")
        << QByteArray("Game") << QByteArray("Game")
        << QStringList{"1000 Shallow.exe", "9000 a/b/c/d/e/Deep.exe"}
        << QStringList{"Shallow.exe"};
    QTest::newRow("deepest searched")
        << QByteArray("Game") << QByteArray("Game")
        << QStringList{"1000 Shallow.exe", "9000 a/b/c/d/Deep.exe"}
        << QStringList{"Deep.exe", "Shallow.exe"};
  }

  void ranksTheExecutableTheGameRunsAsFirst() {
    QFETCH(QByteArray, name);
    QFETCH(QByteArray, installDir);
    QFETCH(QStringList, files);
    QFETCH(QStringList, expected);
    FakeFileSystem fs;
    fs.addFile(kSteam + "/steamapps/appmanifest_1.acf", manifest("1", name, installDir));
    for (const QString& file : files) {
      const qsizetype space = file.indexOf(' ');
      fs.addFile(kSteam + "/steamapps/common/" + installDir + '/' + file.mid(space + 1),
                 file.left(space).toLongLong());
    }

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(scan.games.size(), 1);
    QCOMPARE(scan.games[0].executables, expected);
  }

  // Steamworks Common Redistributables, Proton and the like aren't games.
  void leavesOutGamesWithNoExecutable() {
    FakeFileSystem fs;
    install(fs, kSteam, "945360", "Among Us", "Among Us", "Among Us.exe");
    install(fs, kSteam, "228980", "Steamworks Common Redistributables", "Steamworks Shared",
            "_CommonRedist/vcredist/2022/VC_redist.x64.exe");
    fs.addFile(kSteam + "/steamapps/appmanifest_1.acf", manifest("1", "Empty", "Empty"));
    fs.addDirectory(kSteam + "/steamapps/common/Empty");

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(names(scan), QStringList{"Among Us"});
    QCOMPARE(scan.problems, QStringList());
  }

  void reportsThatSteamIsMissing() {
    FakeFileSystem fs;

    const SteamScan scan = scanSteam(fs, kSteam);

    QCOMPARE(scan.games.size(), 0);
    QCOMPARE(scan.problems.size(), 1);
    QVERIFY2(scan.problems[0].contains(kSteam), qPrintable(scan.problems[0]));
  }
};

QTEST_GUILESS_MAIN(SteamLibraryTest)
#include "tst_steamlibrary.moc"
