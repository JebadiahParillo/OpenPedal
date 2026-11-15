import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window

    required property PedalSession session
    required property UsbSerialLink link
    required property var keyChoices
    required property GameLibrary gameLibrary

    width: 720
    height: 480
    visible: true
    title: qsTr("MacroPedal Configurator")

    header: ConnectionBar {
        session: window.session
        link: window.link
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12

        Label {
            Layout.fillWidth: true
            visible: text !== ""
            text: window.session.error
            color: palette.highlight
            wrapMode: Text.Wrap
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 12

            ProfileList {
                id: profiles
                Layout.preferredWidth: 220
                Layout.fillHeight: true
                session: window.session
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 12

                GameMatchEditor {
                    Layout.fillWidth: true
                    session: window.session
                    library: window.gameLibrary
                    profile: profiles.currentIndex
                }

                TapShortcutEditor {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    session: window.session
                    keyChoices: window.keyChoices
                    profile: profiles.currentIndex
                }
            }
        }
    }
}
