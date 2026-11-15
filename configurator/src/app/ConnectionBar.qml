import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ToolBar {
    id: bar

    required property PedalSession session
    required property PedalConnection connection
    required property AutoConnect autoConnect
    required property BluetoothLink bluetoothLink
    required property UsbSerialLink usbLink

    readonly property bool disconnected: session.state === PedalSession.Disconnected
    readonly property bool overUsb: connection.transport === PedalConnection.Usb

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8

        Label {
            text: qsTr("Connect over")
        }

        ComboBox {
            id: transport
            enabled: bar.disconnected
            textRole: "text"
            valueRole: "value"
            model: [
                { text: qsTr("Bluetooth"), value: PedalConnection.Bluetooth },
                { text: qsTr("USB"), value: PedalConnection.Usb }
            ]
            Component.onCompleted: currentIndex = indexOfValue(bar.connection.transport)
            onActivated: bar.connection.transport = currentValue

            Connections {
                target: bar.connection
                function onTransportChanged() {
                    transport.currentIndex = transport.indexOfValue(bar.connection.transport)
                }
            }
        }

        ComboBox {
            id: ports
            visible: bar.overUsb
            Layout.preferredWidth: 240
            enabled: bar.disconnected
            model: bar.usbLink.availablePorts()
            textRole: "label"
            valueRole: "portName"
            Component.onCompleted: currentIndex = Math.max(0, indexOfValue(bar.usbLink.portName))
            onActivated: bar.usbLink.portName = currentValue
        }

        ToolButton {
            visible: bar.overUsb
            text: qsTr("Refresh")
            enabled: bar.disconnected
            onClicked: {
                ports.model = bar.usbLink.availablePorts()
                ports.currentIndex = Math.max(0, ports.indexOfValue(bar.usbLink.portName))
            }
        }

        Button {
            text: bar.disconnected ? qsTr("Connect") : qsTr("Disconnect")
            enabled: !bar.disconnected
                     || (bar.overUsb ? ports.count > 0 : bar.bluetoothLink.available)
            onClicked: {
                if (bar.disconnected) {
                    if (bar.overUsb)
                        bar.usbLink.portName = ports.currentValue
                    bar.autoConnect.connectNow()
                } else {
                    bar.autoConnect.disconnectNow()
                }
            }
        }

        Item {
            Layout.fillWidth: true
        }
    }
}
