import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window

    required property PedalSession session
    required property PedalConnection connection
    required property BluetoothLink bluetoothLink
    required property UsbSerialLink usbLink
    required property var keyChoices
    required property GameLibrary gameLibrary
    required property AutoConnect autoConnect
    required property ProfileSwitcher switcher

    width: 720
    height: 600
    visible: true
    title: qsTr("MacroPedal Configurator")

    header: ConnectionBar {
        session: window.session
        connection: window.connection
        autoConnect: window.autoConnect
        bluetoothLink: window.bluetoothLink
        usbLink: window.usbLink
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 12

        StatusPanel {
            Layout.fillWidth: true
            session: window.session
            connection: window.connection
            bluetoothLink: window.bluetoothLink
            usbLink: window.usbLink
            switcher: window.switcher
        }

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
