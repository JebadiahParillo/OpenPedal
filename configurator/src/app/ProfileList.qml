import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MacroPedal

// The Profiles, in the Controller's order: add, duplicate, delete and
// reorder them. The selected one is shown in the Profile editor.
Frame {
    id: frame

    required property PedalSession session
    readonly property alias currentIndex: list.currentIndex
    // The chosen Profile's place. Every edit renews the list's model, so
    // the selection is put back from here rather than reset to the top.
    property int selected: 0

    readonly property bool editable: session.state !== PedalSession.Saving && list.count > 0
    readonly property bool hasSelection: currentIndex >= 0 && currentIndex < list.count

    function select(index) {
        if (index < 0)
            return
        selected = index
        restoreSelection()
    }

    function restoreSelection() {
        list.currentIndex = list.count === 0 ? -1 : Math.max(0, Math.min(selected, list.count - 1))
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 4

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: frame.session.profileNames
            // Selection is by click only, so it always goes through select().
            keyNavigationEnabled: false
            onModelChanged: frame.restoreSelection()
            onCountChanged: frame.restoreSelection()

            delegate: ItemDelegate {
                required property int index
                required property string modelData

                width: ListView.view.width
                highlighted: ListView.isCurrentItem
                text: {
                    const tags = []
                    if (index === frame.session.activeProfile)
                        tags.push(qsTr("active"))
                    if (index === frame.session.defaultProfile)
                        tags.push(qsTr("default"))
                    return (index + 1) + ". " + modelData + (tags.length ? " (" + tags.join(", ") + ")" : "")
                }
                onClicked: frame.select(index)
            }

            Label {
                anchors.centerIn: parent
                visible: list.count === 0
                text: qsTr("Connect to see Profiles")
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 2
            enabled: frame.editable

            ToolButton {
                text: "+"
                enabled: list.count < frame.session.maxProfiles
                onClicked: frame.select(frame.session.addProfile())
                ToolTip.visible: hovered
                ToolTip.text: qsTr("New Profile")
            }
            ToolButton {
                text: "⧉"
                enabled: frame.hasSelection && list.count < frame.session.maxProfiles
                onClicked: frame.select(frame.session.duplicateProfile(frame.currentIndex))
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Duplicate Profile")
            }
            ToolButton {
                text: "▲"
                enabled: frame.hasSelection && frame.currentIndex > 0
                onClicked: {
                    const to = frame.currentIndex - 1
                    if (frame.session.moveProfile(frame.currentIndex, to))
                        frame.select(to)
                }
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Move up")
            }
            ToolButton {
                text: "▼"
                enabled: frame.hasSelection && frame.currentIndex < list.count - 1
                onClicked: {
                    const to = frame.currentIndex + 1
                    if (frame.session.moveProfile(frame.currentIndex, to))
                        frame.select(to)
                }
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Move down")
            }
            Item { Layout.fillWidth: true }
            ToolButton {
                text: "🗑"
                enabled: frame.hasSelection && list.count > 1
                onClicked: confirmDelete.open()
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Delete Profile")
            }
        }
    }

    Dialog {
        id: confirmDelete
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: 380
        title: qsTr("Delete Profile")
        standardButtons: Dialog.Yes | Dialog.No

        Label {
            width: confirmDelete.availableWidth
            wrapMode: Text.Wrap
            text: frame.hasSelection
                  ? qsTr("Delete “%1”? It is gone from the Pedal once you save.")
                        .arg(frame.session.profileNames[frame.currentIndex])
                  : ""
        }

        onAccepted: frame.session.removeProfile(frame.currentIndex)
    }
}
