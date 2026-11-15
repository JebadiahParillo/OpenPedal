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
    QStringLiteral("HKEY_CURRENT_USER\\Software\\MacroPedal\\ConfiguratorTests\\Run");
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
    StartWithWindows autostart(kTestKey, "C:/Apps/MacroPedal/MacroPedalConfigurator.exe");
    QVERIFY(!autostart.enabled());
  }

  void turningItOnRegistersTheProgramToStartInTheTray() {
    StartWithWindows autostart(kTestKey, "C:/Apps/MacroPedal/MacroPedalConfigurator.exe");

    autostart.setEnabled(true);

    QVERIFY(autostart.enabled());
    QCOMPARE(QSettings(kTestKey, QSettings::NativeFormat)
                 .value(StartWithWindows::kValueName)
                 .toString(),
             QString("\"C:\\Apps\\MacroPedal\\MacroPedalConfigurator.exe\" --tray"));
  }

  void turningItOffRemovesTheEntry() {
    StartWithWindows autostart(kTestKey, "C:/Apps/MacroPedalConfigurator.exe");
    autostart.setEnabled(true);

    autostart.setEnabled(false);

    QVERIFY(!autostart.enabled());
    QVERIFY(!QSettings(kTestKey, QSettings::NativeFormat)
                 .contains(StartWithWindows::kValueName));
  }

  void aMovedProgramIsPointedAtItsNewPlace() {
    StartWithWindows(kTestKey, "C:/Old/MacroPedalConfigurator.exe").setEnabled(true);
    StartWithWindows moved(kTestKey, "D:/New/MacroPedalConfigurator.exe");

    moved.refresh();

    QCOMPARE(QSettings(kTestKey, QSettings::NativeFormat)
                 .value(StartWithWindows::kValueName)
                 .toString(),
             QString("\"D:\\New\\MacroPedalConfigurator.exe\" --tray"));
  }

  void refreshingLeavesItOffWhenItIsOff() {
    StartWithWindows autostart(kTestKey, "C:/Apps/MacroPedalConfigurator.exe");
    autostart.refresh();
    QVERIFY(!autostart.enabled());
  }

  void cleanupTestCase() {
    QSettings(QStringLiteral("HKEY_CURRENT_USER\\Software\\MacroPedal"),
              QSettings::NativeFormat)
        .remove(QStringLiteral("ConfiguratorTests"));
  }
};

QTEST_GUILESS_MAIN(WindowsAdaptersTest)
#include "tst_windowsadapters.moc"
