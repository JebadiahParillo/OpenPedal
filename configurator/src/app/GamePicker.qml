pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Lists the installed Steam games; picking one gives its executable.
Dialog {
    id: picker

    required property GameLibrary library

    // The game picked, and the executable it runs as (read it in onAccepted).
    readonly property var game: list.currentIndex >= 0 && list.currentIndex < filtered.length
                                ? filtered[list.currentIndex] : null
    readonly property string executable: executables.currentIndex >= 0 ? executables.currentText : ""

    // The games whose name contains the search text.
    readonly property var filtered: {
        const text = search.text.trim().toLowerCase()
        return library.games.filter(g => text === "" || g.name.toLowerCase().includes(text))
    }

    title: qsTr("Choose a game")
    modal: true
    standardButtons: Dialog.Ok | Dialog.Cancel
    width: Math.min(560, parent ? parent.width - 32 : 560)
    height: Math.min(520, parent ? parent.height - 32 : 520)

    onOpened: {
        search.text = ""
        list.currentIndex = -1
        if (library.games.length === 0)
            library.refresh()
        search.forceActiveFocus()
    }
    Component.onCompleted: standardButton(Dialog.Ok).enabled = Qt.binding(() => picker.executable !== "")

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        RowLayout {
            Layout.fillWidth: true
            TextField {
                id: search
                Layout.fillWidth: true
                placeholderText: qsTr("Search Steam games")
            }
            Button {
                text: qsTr("Refresh")
                enabled: !picker.library.scanning
                onClicked: picker.library.refresh()
            }
        }

        Frame {
            Layout.fillWidth: true
            Layout.fillHeight: true
            padding: 0

            ListView {
                id: list
                anchors.fill: parent
                clip: true
                model: picker.filtered
                // Nothing is picked until the user picks it, also after a
                // search or a rescan.
                currentIndex: -1
                onModelChanged: currentIndex = -1
                ScrollBar.vertical: ScrollBar {}

                delegate: ItemDelegate {
                    required property int index
                    required property var modelData

                    width: ListView.view.width
                    highlighted: ListView.isCurrentItem
                    text: modelData.name
                    onClicked: list.currentIndex = index
                    onDoubleClicked: {
                        list.currentIndex = index
                        picker.accept()
                    }
                }

                BusyIndicator {
                    anchors.centerIn: parent
                    running: picker.library.scanning
                }
                Label {
                    anchors.centerIn: parent
                    width: parent.width - 32
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    visible: !picker.library.scanning && list.count === 0
                    text: picker.library.games.length === 0
                          ? qsTr("No Steam games found. For other games, use Browse for .exe.")
                          : qsTr("No game matches “%1”.").arg(search.text)
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: picker.game !== null
            Label { text: qsTr("Runs as") }
            ComboBox {
                id: executables
                Layout.fillWidth: true
                // Best guess first; games can ship several (a launcher, a DX12 build).
                // ComboBox starts each new list at its first entry.
                model: picker.game ? picker.game.executables : []
            }
        }

        Label {
            Layout.fillWidth: true
            visible: picker.game !== null
            wrapMode: Text.Wrap
            font.italic: true
            text: qsTr("If the Profile doesn't switch while you play, pick another "
                       + "executable here, or use Browse for .exe.")
        }

        Label {
            Layout.fillWidth: true
            visible: picker.library.problems.length > 0
            wrapMode: Text.Wrap
            color: palette.placeholderText
            text: picker.library.problems.join("\n")
        }
    }
}
