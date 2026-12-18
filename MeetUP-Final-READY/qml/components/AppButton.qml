import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MeetUP

Button {
    id: root
    property bool primary: true
    property bool danger: false
    property string iconSource: ""
    implicitHeight: 52
    padding: 18
    leftPadding: 18
    rightPadding: 18
    font.pixelSize: 16
    font.weight: Font.Medium
    ToolTip.visible: false

    contentItem: RowLayout {
        spacing: 10
        Image {
            visible: root.iconSource.length > 0
            source: Theme.darkMode ? root.iconSource.replace(/\.svg$/, "-white.svg") : root.iconSource
            sourceSize: Qt.size(22, 22)
            Layout.alignment: Qt.AlignVCenter
        }
        Text {
            text: root.text
            color: root.primary ? "#FFFFFF" : (root.danger ? Theme.danger : Theme.text)
            font: root.font
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            elide: Text.ElideRight
        }
    }
    background: Rectangle {
        radius: 14
        color: !root.enabled ? Theme.border
            : root.primary ? (root.down ? Theme.primaryPressed : (root.danger ? Theme.danger : Theme.primary))
            : (root.down ? Theme.surfaceMuted : Theme.surface)
        border.color: root.primary ? "transparent" : Theme.border
        border.width: 1
    }
}

