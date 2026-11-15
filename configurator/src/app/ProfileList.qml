import QtQuick
import QtQuick.Controls

Frame {
    id: frame

    required property PedalSession session
    property alias currentIndex: list.currentIndex

    ListView {
        id: list
        anchors.fill: parent
        clip: true
        model: frame.session.profileNames
        onCountChanged: if (currentIndex < 0 || currentIndex >= count) currentIndex = count > 0 ? 0 : -1

        delegate: ItemDelegate {
            required property int index
            required property string modelData

            width: ListView.view.width
            highlighted: ListView.isCurrentItem
            text: index === frame.session.activeProfile
                  ? qsTr("%1 (active)").arg(modelData) : modelData
            onClicked: list.currentIndex = index
        }

        Label {
            anchors.centerIn: parent
            visible: list.count === 0
            text: qsTr("Connect to see Profiles")
        }
    }
}
