import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ToolBar {
    id: bar

    required property PedalSession session
    required property UsbSerialLink link

    readonly property bool disconnected: session.state === PedalSession.Disconnected

    function statusText() {
        switch (session.state) {
        case PedalSession.Connecting: return qsTr("Connecting…")
        case PedalSession.Reading: return qsTr("Reading the configuration…")
        case PedalSession.Ready: return qsTr("Connected · firmware %1").arg(session.firmwareVersion)
        case PedalSession.Saving: return qsTr("Saving…")
        }
        return qsTr("Not connected")
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 8
        anchors.rightMargin: 8

        Label {
            text: qsTr("USB port")
        }

        ComboBox {
            id: ports
            Layout.preferredWidth: 260
            enabled: bar.disconnected
            model: bar.link.availablePorts()
            textRole: "label"
            valueRole: "portName"
            Component.onCompleted: currentIndex = Math.max(0, indexOfValue(bar.link.portName))
            onActivated: bar.link.portName = currentValue
        }

        ToolButton {
            text: qsTr("Refresh")
            enabled: bar.disconnected
            onClicked: {
                ports.model = bar.link.availablePorts()
                ports.currentIndex = Math.max(0, ports.indexOfValue(bar.link.portName))
            }
        }

        Button {
            text: bar.disconnected ? qsTr("Connect") : qsTr("Disconnect")
            enabled: bar.disconnected ? ports.count > 0 : true
            onClicked: {
                if (bar.disconnected) {
                    bar.link.portName = ports.currentValue
                    bar.session.connectToPedal()
                } else {
                    bar.session.disconnectFromPedal()
                }
            }
        }

        Label {
            Layout.fillWidth: true
            text: bar.statusText()
            elide: Text.ElideRight
        }
    }
}
