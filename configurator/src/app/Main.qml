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
    required property StartWithWindows autostart

    width: 960
    height: 760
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

        TabBar {
            id: tabs
            Layout.fillWidth: true
            TabButton { text: qsTr("Profiles") }
            TabButton { text: qsTr("Settings") }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabs.currentIndex

            RowLayout {
                spacing: 12

                ProfileList {
                    id: profiles
                    Layout.preferredWidth: 220
                    Layout.fillHeight: true
                    session: window.session
                }

                ProfileEditor {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    session: window.session
                    library: window.gameLibrary
                    keyChoices: window.keyChoices
                    profile: profiles.currentIndex
                }
            }

            SettingsPanel {
                session: window.session
                autostart: window.autostart
            }
        }
    }
}
