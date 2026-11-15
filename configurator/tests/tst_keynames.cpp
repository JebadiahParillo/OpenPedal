// The keys a Shortcut can use, and how a Shortcut reads in words.
#include <QSet>
#include <QTest>

#include "KeyNames.h"

class KeyNamesTest : public QObject {
  Q_OBJECT

 private slots:
  void theSpecsKeysAreAllOffered() {
    QSet<QString> names;
    for (const KeyName& key : shortcutKeys()) names.insert(key.name);
    for (int f = 1; f <= 24; ++f) QVERIFY(names.contains(QStringLiteral("F%1").arg(f)));
    for (const char* name : {"A", "Z", "0", "9", "Enter", "Escape", "Space", "Tab",
                             "Up", "Down", "Left", "Right", "Home", "End",
                             "Page Up", "Page Down", "Insert", "Delete", "Backspace"})
      QVERIFY2(names.contains(QString(name)), name);
  }

  void eachKeyIsOfferedOnce() {
    QSet<int> usages;
    QSet<QString> names;
    for (const KeyName& key : shortcutKeys()) {
      QVERIFY2(!usages.contains(key.usage), qPrintable(key.name));
      QVERIFY2(!names.contains(key.name), qPrintable(key.name));
      usages.insert(key.usage);
      names.insert(key.name);
    }
  }

  void keysAreNamedByTheirHidUsage() {
    QCOMPARE(keyName(0x10), QString("M"));
    QCOMPARE(keyName(0x27), QString("0"));
    QCOMPARE(keyName(0x3A), QString("F1"));
    QCOMPARE(keyName(0x73), QString("F24"));
    QCOMPARE(keyName(0x28), QString("Enter"));
    QCOMPARE(keyName(0x87), QString("Key 0x87"));  // not offered, still readable
  }

  void aShortcutReadsModifiersFirstInAFixedOrder() {
    QCOMPARE(describeShortcut(0x03, 0x10), QString("Ctrl+Shift+M"));
    QCOMPARE(describeShortcut(0x0F, 0x3A), QString("Ctrl+Shift+Alt+Win+F1"));
    QCOMPARE(describeShortcut(0x00, 0x29), QString("Escape"));
    QCOMPARE(describeShortcut(0x40, 0x10), QString("Alt+M"));  // right Alt
  }
};

QTEST_GUILESS_MAIN(KeyNamesTest)
#include "tst_keynames.moc"
