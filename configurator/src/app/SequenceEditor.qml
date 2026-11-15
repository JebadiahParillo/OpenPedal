import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MacroPedal

// A Sequence's steps: Shortcuts, typed text and Pauses, played in order.
// Each change hands the whole new step list to stepsEdited.
ColumnLayout {
    id: sequence

    required property PedalSession session
    required property var keyChoices
    property var steps: []
    readonly property int maxSteps: session.maxSequenceSteps
    readonly property int maxTextChars: session.maxTextStepChars

    signal stepsEdited(var steps)

    function copy() { return JSON.parse(JSON.stringify(steps)) }

    function replaceStep(index, changes) {
        const next = copy()
        Object.assign(next[index], changes)
        stepsEdited(next)
    }

    function moveStep(index, by) {
        const next = copy()
        const step = next.splice(index, 1)[0]
        next.splice(index + by, 0, step)
        stepsEdited(next)
    }

    function removeStep(index) {
        const next = copy()
        next.splice(index, 1)
        stepsEdited(next)
    }

    function addStep(step) {
        const next = copy()
        next.push(Object.assign({ modifiers: 0, key: 0, sides: 0, text: "", pauseMs: 0 }, step))
        stepsEdited(next)
    }

    spacing: 4

    Label {
        visible: sequence.steps.length === 0
        text: qsTr("No steps yet: add a Shortcut, text or a Pause.")
        opacity: 0.7
    }

    Repeater {
        model: sequence.steps

        delegate: RowLayout {
            id: row

            required property var modelData
            required property int index

            Layout.fillWidth: true
            spacing: 4

            Label {
                Layout.preferredWidth: 24
                text: (row.index + 1) + "."
                horizontalAlignment: Text.AlignRight
            }

            ShortcutPicker {
                visible: row.modelData.type === PedalSession.ShortcutStep
                keyChoices: sequence.keyChoices
                shortcut: row.modelData
                onEdited: (modifiers, key) => sequence.replaceStep(row.index, { modifiers: modifiers, key: key })
            }

            TextField {
                visible: row.modelData.type === PedalSession.TextStep
                Layout.fillWidth: true
                text: row.modelData.text
                maximumLength: sequence.maxTextChars
                placeholderText: qsTr("Text to type, e.g. /dance")
                onEditingFinished: if (text !== row.modelData.text) sequence.replaceStep(row.index, { text: text })
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Typed as on a US keyboard layout; up to %1 characters.").arg(sequence.maxTextChars)
            }

            Label {
                visible: row.modelData.type === PedalSession.PauseStep
                text: qsTr("Pause")
            }
            SpinBox {
                visible: row.modelData.type === PedalSession.PauseStep
                from: 0
                to: 65535
                stepSize: 50
                editable: true
                value: row.modelData.pauseMs
                onValueModified: sequence.replaceStep(row.index, { pauseMs: value })
            }
            Label {
                visible: row.modelData.type === PedalSession.PauseStep
                text: qsTr("ms")
            }

            Item { Layout.fillWidth: row.modelData.type !== PedalSession.TextStep }

            ToolButton {
                text: "▲"
                enabled: row.index > 0
                onClicked: sequence.moveStep(row.index, -1)
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Move up")
            }
            ToolButton {
                text: "▼"
                enabled: row.index < sequence.steps.length - 1
                onClicked: sequence.moveStep(row.index, 1)
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Move down")
            }
            ToolButton {
                text: "✕"
                onClicked: sequence.removeStep(row.index)
                ToolTip.visible: hovered
                ToolTip.text: qsTr("Remove step")
            }
        }
    }

    RowLayout {
        spacing: 4
        enabled: sequence.steps.length < sequence.maxSteps

        Button {
            // A new Shortcut step needs a key; Enter is the usual first one.
            text: qsTr("+ Shortcut")
            onClicked: sequence.addStep({ type: PedalSession.ShortcutStep, key: 0x28 })
        }
        Button {
            text: qsTr("+ Text")
            onClicked: sequence.addStep({ type: PedalSession.TextStep })
        }
        Button {
            text: qsTr("+ Pause")
            onClicked: sequence.addStep({ type: PedalSession.PauseStep, pauseMs: 100 })
        }
        Label {
            text: qsTr("%1 of %2 steps").arg(sequence.steps.length).arg(sequence.maxSteps)
            opacity: 0.7
        }
    }
}
