import QtQuick
import QtQuick.Layouts
import MeetUP

Rectangle {
    id: root
    property string title: ""
    property string value: "0"
    property color accent: Theme.primary
    implicitHeight: 78
    radius: 16
    color: Theme.surface
    border.color: Theme.border
    border.width: 1
    ColumnLayout {
        anchors.centerIn: parent
        spacing: 2
        Text {
            text: root.value
            color: root.accent
            font.pixelSize: 25
            font.weight: Font.DemiBold
            Layout.alignment: Qt.AlignHCenter
        }
        Text {
            text: root.title
            color: Theme.textMuted
            font.pixelSize: 12
            Layout.alignment: Qt.AlignHCenter
        }
    }
}

