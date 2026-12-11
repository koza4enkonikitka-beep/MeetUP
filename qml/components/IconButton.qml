import QtQuick
import QtQuick.Controls
import MeetUP

Button {
    id: root
    property string iconSource: ""
    property color backgroundColor: Theme.surfaceMuted
    implicitWidth: 54
    implicitHeight: 54
    padding: 13
    hoverEnabled: true
    contentItem: Image {
        source: root.iconSource
        width: root.availableWidth
        height: root.availableHeight
        sourceSize: Qt.size(Math.max(1, root.availableWidth), Math.max(1, root.availableHeight))
        fillMode: Image.PreserveAspectFit
    }
    background: Rectangle {
        radius: 12
        color: root.down ? Theme.border : root.backgroundColor
    }
    ToolTip.visible: hovered && ToolTip.text.length > 0
    ToolTip.delay: 500
}
