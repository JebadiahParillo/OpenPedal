// The app's Action editor (ActionEditor.qml) on a real session, with the real
// Controller core behind it: what the controls show is what the Gesture holds.
#include <QMetaObject>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickView>
#include <QTest>
#include <QUrl>

#include "ControllerLink.h"
#include "KeyNames.h"
#include "PedalSession.h"

namespace {

const int kKeyB = 0x05;
const int kKeyS = 0x16;

QVariantMap shortcutStep(int modifiers, int key) {
  return {{"type", PedalSession::ShortcutStep}, {"modifiers", modifiers}, {"key", key}};
}

// The key list, as main.cpp hands it to the QML.
QVariantList keyChoices() {
  QVariantList choices;
  for (const KeyName& key : shortcutKeys())
    choices.append(QVariantMap{{"name", key.name}, {"usage", key.usage}});
  return choices;
}

// Items under root (visual children, so Repeater rows too), in order, that
// have the given property.
void collect(QQuickItem* root, const char* property, QList<QQuickItem*>& found) {
  if (root->metaObject()->indexOfProperty(property) >= 0) found << root;
  for (QQuickItem* child : root->childItems()) collect(child, property, found);
}

// The Shortcut pickers of a Sequence's steps (the first picker is the one for
// a plain Shortcut or Hold).
QList<QQuickItem*> stepPickers(const QQuickView& view) {
  QList<QQuickItem*> pickers;
  collect(view.rootObject(), "shortcut", pickers);
  return pickers.mid(1);
}

QStringList shownKeys(const QQuickView& view) {
  QStringList keys;
  for (QQuickItem* picker : stepPickers(view)) {
    QList<QQuickItem*> dropdowns;
    collect(picker, "displayText", dropdowns);
    // The dropdown comes first; parts of it may have a displayText too.
    if (!dropdowns.isEmpty()) keys << dropdowns.first()->property("displayText").toString();
  }
  return keys;
}

}  // namespace

class ActionEditorTest : public QObject {
  Q_OBJECT

 private:
  // Loads the Controller's configuration and binds Ctrl+S, Ctrl+B to its Tap.
  static bool bindSequence(PedalSession& session) {
    session.connectToPedal();
    if (!QTest::qWaitFor([&] { return session.state() == PedalSession::State::Ready; }, 2000))
      return false;
    return session.setAction(
        0, PedalSession::Tap,
        {{"type", PedalSession::SequenceAction},
         {"steps", QVariantList{shortcutStep(PedalSession::Ctrl, kKeyS),
                                shortcutStep(PedalSession::Ctrl, kKeyB)}}});
  }

  static bool showEditor(QQuickView& view, PedalSession& session) {
    view.setInitialProperties({{"session", QVariant::fromValue(&session)},
                               {"keyChoices", keyChoices()},
                               {"profile", 0},
                               {"gesture", int(PedalSession::Tap)},
                               {"gestureName", "Tap"}});
    view.setSource(QUrl::fromLocalFile(QStringLiteral(QML_DIR "/ActionEditor.qml")));
    return view.status() == QQuickView::Ready;
  }

 private slots:
  void initTestCase() {
    QQuickStyle::setStyle("Fusion");  // as the app does
    qmlRegisterUncreatableType<PedalSession>("OpenPedal", 1, 0, "PedalSession",
                                             "Created by the app");
  }

  void sequenceStepsShowTheirKeys() {
    ControllerLink pedal;
    PedalSession session(pedal);
    QVERIFY(bindSequence(session));
    QQuickView view;
    QVERIFY(showEditor(view, session));

    QCOMPARE(shownKeys(view), QStringList({"S", "B"}));
  }

  // Ticking a modifier hands over the key the dropdown holds with it.
  void aStepKeepsItsKeyWhenAModifierChanges() {
    ControllerLink pedal;
    PedalSession session(pedal);
    QVERIFY(bindSequence(session));
    QQuickView view;
    QVERIFY(showEditor(view, session));

    QList<QQuickItem*> boxes;
    collect(stepPickers(view).at(0), "checkState", boxes);
    QCOMPARE(boxes.at(1)->property("text").toString(), QString("Shift"));
    boxes.at(1)->setProperty("checked", true);
    QMetaObject::invokeMethod(boxes.at(1), "toggled");

    QCOMPARE(session.error(), QString());
    QCOMPARE(session.actionDescription(0, PedalSession::Tap), QString("Ctrl+Shift+S, Ctrl+B"));
    QTRY_COMPARE(shownKeys(view), QStringList({"S", "B"}));
  }
};

QTEST_MAIN(ActionEditorTest)
#include "tst_actioneditor.moc"
