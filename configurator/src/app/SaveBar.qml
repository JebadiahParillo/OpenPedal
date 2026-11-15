import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MacroPedal

// Save to Controller / Discard changes, for whatever waits unsaved.
RowLayout {
    id: bar

    required property PedalSession session

    readonly property bool canAct: session.state === PedalSession.Ready && session.hasUnsavedChanges

    Button {
        text: qsTr("Save to Controller")
        highlighted: true
        enabled: bar.canAct
        onClicked: bar.session.save()
    }
    Button {
        text: qsTr("Discard changes")
        enabled: bar.canAct
        onClicked: bar.session.reload()
    }
    Label {
        visible: bar.session.hasUnsavedChanges
        text: qsTr("Unsaved changes")
        opacity: 0.7
    }
}
