// The app's Windows adapters against the real system: the foreground
// watcher's process lookup, and the start-with-Windows Run entry (written to
// a throwaway key, never the real Run key).
#include <QCoreApplication>
#include <QFileInfo>
#include <QSettings>
#include <QTest>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "StartWithWindows.h"
#include "Win32ForegroundProgram.h"

namespace {
const QString kTestKey =
    QStringLiteral("HKEY_CURRENT_USER\\Software\\OpenPedal\\ConfiguratorTests\\Run");
}

class WindowsAdaptersTest : public QObject {
  Q_OBJECT

 private slots:
  void cleanup() {
    QSettings(kTestKey, QSettings::NativeFormat).remove(QString());
  }

  // --- Foreground program --------------------------------------------------

  void aProcessIsNamedByItsExecutable() {
    const QString name = Win32ForegroundProgram::executableOf(GetCurrentProcessId());
    QCOMPARE(name.toLower(),
             QFileInfo(QCoreApplication::applicationFilePath()).fileName().toLower());
  }

  void aProcessThatDoesNotExistHasNoName() {
    // Process IDs are multiples of 4, so this one never exists.
    QVERIFY(Win32ForegroundProgram::executableOf(3).isEmpty());
  }

  // --- Start with Windows ----------------------------------------------------

  void itIsOffUntilTurnedOn() {
    StartWithWindows autostart(kTestKey, "C:/Apps/OpenPedal/OpenPedalConfigurator.exe");
    QVERIFY(!autostart.enabled());
  }

  void turningItOnRegistersTheProgramToStartInTheTray() {
    StartWithWindows autostart(kTestKey, "C:/Apps/OpenPedal/OpenPedalConfigurator.exe");

    autostart.setEnabled(true);

    QVERIFY(autostart.enabled());
    QCOMPARE(QSettings(kTestKey, QSettings::NativeFormat)
                 .value(StartWithWindows::kValueName)
                 .toString(),
             QString("\"C:\\Apps\\OpenPedal\\OpenPedalConfigurator.exe\" --tray"));
  }

  void turningItOffRemovesTheEntry() {
    StartWithWindows autostart(kTestKey, "C:/Apps/OpenPedalConfigurator.exe");
    autostart.setEnabled(true);

    autostart.setEnabled(false);

    QVERIFY(!autostart.enabled());
    QVERIFY(!QSettings(kTestKey, QSettings::NativeFormat)
                 .contains(StartWithWindows::kValueName));
  }

  void aMovedProgramIsPointedAtItsNewPlace() {
    StartWithWindows(kTestKey, "C:/Old/OpenPedalConfigurator.exe").setEnabled(true);
    StartWithWindows moved(kTestKey, "D:/New/OpenPedalConfigurator.exe");

    moved.refresh();

    QCOMPARE(QSettings(kTestKey, QSettings::NativeFormat)
                 .value(StartWithWindows::kValueName)
                 .toString(),
             QString("\"D:\\New\\OpenPedalConfigurator.exe\" --tray"));
  }

  void refreshingLeavesItOffWhenItIsOff() {
    StartWithWindows autostart(kTestKey, "C:/Apps/OpenPedalConfigurator.exe");
    autostart.refresh();
    QVERIFY(!autostart.enabled());
  }

  void cleanupTestCase() {
    QSettings(QStringLiteral("HKEY_CURRENT_USER\\Software\\OpenPedal"),
              QSettings::NativeFormat)
        .remove(QStringLiteral("ConfiguratorTests"));
  }
};

QTEST_GUILESS_MAIN(WindowsAdaptersTest)
#include "tst_windowsadapters.moc"
