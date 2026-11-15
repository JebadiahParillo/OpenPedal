import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts

// A Profile's Game Match: picked from the Steam games, or browsed for.
Frame {
    id: editor

    required property PedalSession session
    required property GameLibrary library
    required property int profile

    readonly property bool hasProfile: profile >= 0 && profile < session.profileNames.length
    // The Profile's Game Match as the Configurator core holds it.
    property string gameMatch: ""

    function refresh() {
        gameMatch = hasProfile ? session.gameMatch(profile) : ""
    }

    visible: hasProfile
    onProfileChanged: refresh()
    Component.onCompleted: refresh()

    Connections {
        target: editor.session
        function onConfigChanged() { editor.refresh() }
    }

    RowLayout {
        anchors.fill: parent
        spacing: 8
        // Like the Tap editor: edits wait, unsaved, while disconnected.
        enabled: editor.session.state !== PedalSession.Saving

        Label {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: editor.gameMatch !== ""
                  ? qsTr("Game Match: <b>%1</b>").arg(editor.gameMatch)
                  : qsTr("Game Match: none")
            textFormat: Text.StyledText
        }
        Button {
            text: qsTr("Choose game…")
            onClicked: picker.open()
        }
        Button {
            text: qsTr("Browse for .exe…")
            onClicked: browse.open()
        }
        Button {
            text: qsTr("Clear")
            visible: editor.gameMatch !== ""
            onClicked: editor.session.setGameMatch(editor.profile, "")
        }
    }

    GamePicker {
        id: picker
        parent: Overlay.overlay
        anchors.centerIn: parent
        library: editor.library
        onAccepted: editor.session.setGameMatch(editor.profile, executable)
    }

    FileDialog {
        id: browse
        title: qsTr("Choose the game's executable")
        nameFilters: [qsTr("Programs (*.exe)")]
        onAccepted: editor.session.setGameMatch(editor.profile, editor.library.localPath(selectedFile))
    }
}
