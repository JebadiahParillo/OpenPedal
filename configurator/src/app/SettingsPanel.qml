import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MacroPedal

// The settings stored on the Controller (Idle Timeout, Profile Cycle,
// Default Profile), which wait unsaved like Profile edits, plus Start with
// Windows (this PC only) and Forget pairing.
Frame {
    id: panel

    required property PedalSession session
    required property StartWithWindows autostart

    readonly property bool ready: session.state === PedalSession.Ready

    // A grey explanation under a setting (after an empty first cell).
    component HelpText: Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
        opacity: 0.7
    }

    // The SpinBox counts whole minutes, which is all the Configurator writes;
    // the core holds seconds. A Controller set otherwise (by hand, over USB)
    // shows rounded, and keeps its value until the Idle Timeout is changed.
    // A timeout of a few seconds shows as 1 minute rather than as "Never".
    function minutesOf(seconds) {
        return seconds <= 0 ? 0 : Math.max(1, Math.round(seconds / 60))
    }

    function refresh() {
        if (!session.loaded)
            return
        idleSpin.value = minutesOf(session.idleTimeoutSeconds)
        cycleSwitch.checked = session.profileCycleEnabled
        defaultBox.currentIndex = session.defaultProfile
    }

    Component.onCompleted: refresh()

    Connections {
        target: panel.session
        function onConfigChanged() { panel.refresh() }
        function onPairingForgotten() { forgotten.open() }
    }

    ScrollView {
        anchors.fill: parent
        contentWidth: availableWidth

        ColumnLayout {
            width: parent.width
            spacing: 12

            GroupBox {
                Layout.fillWidth: true
                title: qsTr("Controller")
                enabled: panel.session.loaded

                GridLayout {
                    anchors.fill: parent
                    columns: 2
                    columnSpacing: 12
                    rowSpacing: 6

                    Label { text: qsTr("Idle Timeout") }
                    RowLayout {
                        SpinBox {
                            id: idleSpin
                            from: 0
                            // A day, or longer if the Controller already has it.
                            to: Math.max(24 * 60, panel.minutesOf(panel.session.idleTimeoutSeconds))
                            editable: true
                            textFromValue: (value, locale) => value === 0
                                           ? qsTr("Never") : qsTr("%n min", "", value)
                            valueFromText: (text, locale) => {
                                const n = parseInt(text)
                                return isNaN(n) ? 0 : n
                            }
                            onValueModified: {
                                if (!panel.session.setIdleTimeoutSeconds(value * 60))
                                    panel.refresh()
                            }
                        }
                    }
                    Item { width: 1 }
                    HelpText {
                        text: qsTr("On battery, the Controller Sleeps after this long without "
                                   + "a press. The press that wakes it does nothing else. "
                                   + "Never keeps it awake, which drains the battery sooner.")
                    }

                    Label { text: qsTr("Profile Cycle") }
                    Switch {
                        id: cycleSwitch
                        text: checked ? qsTr("On") : qsTr("Off")
                        onToggled: {
                            if (!panel.session.setProfileCycleEnabled(checked))
                                panel.refresh()
                        }
                    }
                    Item { width: 1 }
                    HelpText {
                        text: qsTr("Hold the Pedal 3 seconds or more to step to the next "
                                   + "Profile; the LED blinks its number. While it is on, "
                                   + "a Long Press fires when you let go. Profiles with a "
                                   + "Hold never cycle.")
                    }

                    Label { text: qsTr("Default Profile") }
                    ComboBox {
                        id: defaultBox
                        Layout.preferredWidth: 240
                        model: panel.session.profileNames
                        onActivated: index => {
                            if (!panel.session.setDefaultProfile(index))
                                panel.refresh()
                        }
                        // A new model resets the selection.
                        onModelChanged: panel.refresh()
                    }
                    Item { width: 1 }
                    HelpText {
                        text: qsTr("Used when the program in front matches no Profile's game.")
                    }
                }
            }

            SaveBar {
                session: panel.session
            }

            GroupBox {
                Layout.fillWidth: true
                title: qsTr("This PC")

                CheckBox {
                    text: qsTr("Start with Windows (in the tray)")
                    checked: panel.autostart.enabled
                    onToggled: {
                        panel.autostart.enabled = checked
                        // Clicking broke the binding; follow the tray's toggle too.
                        checked = Qt.binding(() => panel.autostart.enabled)
                    }
                }
            }

            GroupBox {
                Layout.fillWidth: true
                title: qsTr("Pairing")

                ColumnLayout {
                    anchors.fill: parent

                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        text: qsTr("To use the Pedal with another computer, make it forget "
                                   + "this one. Its Profiles and settings stay as they are.")
                    }
                    RowLayout {
                        Button {
                            text: qsTr("Forget pairing…")
                            enabled: panel.ready && !panel.session.hasUnsavedChanges
                            onClicked: confirmForget.open()
                        }
                        Label {
                            visible: panel.ready && panel.session.hasUnsavedChanges
                            text: qsTr("Save or discard your changes first.")
                            opacity: 0.7
                        }
                    }
                }
            }
        }
    }

    Dialog {
        id: confirmForget
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: 420
        title: qsTr("Forget pairing")
        standardButtons: Dialog.Yes | Dialog.No

        Label {
            width: confirmForget.availableWidth
            wrapMode: Text.Wrap
            text: qsTr("The Controller will forget every computer it is paired with over "
                       + "Bluetooth, this one included. A Bluetooth connection to it ends; "
                       + "over USB the Configurator stays connected. Until it is paired "
                       + "again, the Pedal types nothing over Bluetooth.\n\nForget pairing?")
        }

        onAccepted: panel.session.forgetPairing()
    }

    Dialog {
        id: forgotten
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        width: 420
        title: qsTr("Pairing forgotten")
        standardButtons: Dialog.Ok

        ColumnLayout {
            width: forgotten.availableWidth

            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: qsTr("The Controller is ready to pair with another computer. On this "
                           + "PC, remove MacroPedal from Bluetooth devices too, or Windows "
                           + "keeps trying to reconnect with the old pairing.")
            }
            Button {
                text: qsTr("Open Bluetooth settings")
                onClicked: Qt.openUrlExternally("ms-settings:bluetooth")
            }
        }
    }
}
