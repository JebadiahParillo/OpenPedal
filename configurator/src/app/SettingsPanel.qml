import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MacroPedal

// The settings for the whole Pedal (Idle Timeout, Profile Cycle, Default
// Profile), which wait unsaved like Profile edits, plus Start with Windows
// (this PC only) and Forget pairing.
Frame {
    id: panel

    required property PedalSession session
    required property StartWithWindows autostart

    readonly property bool loaded: session.idleTimeoutSeconds >= 0
    readonly property bool ready: session.state === PedalSession.Ready

    // The SpinBox counts minutes; the core holds seconds. A timeout of a few
    // seconds still shows as 1 minute rather than as "Never".
    function minutesOf(seconds) {
        return seconds <= 0 ? 0 : Math.max(1, Math.round(seconds / 60))
    }

    function refresh() {
        if (!loaded)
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
                title: qsTr("Pedal")
                enabled: panel.loaded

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
                            to: 24 * 60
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
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        text: qsTr("On battery, the Pedal Sleeps after this long without a "
                                   + "press. The press that wakes it does nothing else. "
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
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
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
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.Wrap
                        opacity: 0.7
                        text: qsTr("Used when the program in front matches no Profile's game.")
                    }
                }
            }

            RowLayout {
                Button {
                    text: qsTr("Save to Controller")
                    highlighted: true
                    enabled: panel.ready && panel.session.hasUnsavedChanges
                    onClicked: panel.session.save()
                }
                Button {
                    text: qsTr("Discard changes")
                    enabled: panel.ready && panel.session.hasUnsavedChanges
                    onClicked: panel.session.reload()
                }
                Label {
                    visible: panel.session.hasUnsavedChanges
                    text: qsTr("Unsaved changes")
                    opacity: 0.7
                }
            }

            GroupBox {
                Layout.fillWidth: true
                title: qsTr("This PC")

                CheckBox {
                    text: qsTr("Start with Windows (in the tray)")
                    checked: panel.autostart.enabled
                    onToggled: panel.autostart.enabled = checked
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
            text: qsTr("The Pedal will forget every computer it is paired with, this one "
                       + "included, and the Configurator will disconnect. Until you pair "
                       + "it again, it types nothing over Bluetooth.\n\nForget pairing?")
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
                text: qsTr("The Pedal is ready to pair with another computer. On this "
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
