import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The Pedal at a glance: connection, battery, Active Profile and firmware,
// plus a warning when the Controller speaks another protocol version.
Frame {
    id: panel

    required property PedalSession session
    required property PedalConnection connection
    required property BluetoothLink bluetoothLink
    required property UsbSerialLink usbLink
    required property ProfileSwitcher switcher

    readonly property bool overUsb: connection.transport === PedalConnection.Usb
    readonly property bool connected: session.state === PedalSession.Ready
                                      || session.state === PedalSession.Saving
    readonly property int lowBatteryPercent: 20

    function connectionText() {
        const via = overUsb ? qsTr("USB (%1)").arg(usbLink.portName)
                            : (bluetoothLink.controllerName || qsTr("Bluetooth"))
        switch (session.state) {
        case PedalSession.Connecting: return qsTr("Connecting over %1…").arg(via)
        case PedalSession.Reading: return qsTr("Reading the configuration…")
        case PedalSession.Saving: return qsTr("Saving over %1…").arg(via)
        case PedalSession.Ready: return qsTr("Connected over %1").arg(via)
        }
        if (!overUsb && !bluetoothLink.available)
            return bluetoothLink.unavailableReason
        return qsTr("Not connected")
    }

    function batteryText() {
        if (!connected)
            return "—"
        if (session.battery < 0)
            return qsTr("Unknown")
        return session.battery < lowBatteryPercent ? qsTr("%1 % (charge soon)").arg(session.battery)
                                            : qsTr("%1 %").arg(session.battery)
    }

    function activeProfileText() {
        const active = session.activeProfile
        if (!connected || active < 0 || active >= session.profileNames.length)
            return "—"
        return session.profileNames[active]
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 6

        GridLayout {
            Layout.fillWidth: true
            columns: 4
            columnSpacing: 12
            rowSpacing: 4

            Label { text: qsTr("Connection"); opacity: 0.7 }
            Label {
                Layout.fillWidth: true
                Layout.columnSpan: 3
                text: panel.connectionText()
                elide: Text.ElideRight
            }

            Label { text: qsTr("Battery"); opacity: 0.7 }
            Label {
                Layout.fillWidth: true
                text: panel.batteryText()
                color: panel.connected && panel.session.battery >= 0
                       && panel.session.battery < panel.lowBatteryPercent
                       ? palette.highlight : palette.windowText
            }

            Label { text: qsTr("Firmware"); opacity: 0.7 }
            Label {
                Layout.fillWidth: true
                text: panel.session.firmwareVersion || "—"
            }

            Label { text: qsTr("Active Profile"); opacity: 0.7 }
            Label {
                Layout.fillWidth: true
                Layout.columnSpan: 3
                text: panel.activeProfileText()
                elide: Text.ElideRight
            }

            Label { text: qsTr("Foreground program"); opacity: 0.7 }
            Label {
                Layout.fillWidth: true
                Layout.columnSpan: 3
                text: panel.switcher.foregroundExecutable || "—"
                elide: Text.ElideRight
            }
        }

        Label {
            Layout.fillWidth: true
            visible: text !== ""
            text: panel.session.protocolWarning
            wrapMode: Text.Wrap
            font.bold: true
            color: palette.highlight
        }
    }
}
