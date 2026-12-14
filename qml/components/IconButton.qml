import QtQuick
import QtQuick.Controls
import MeetUP

Button {
    id: root
    property string iconSource: ""
    property color backgroundColor: Theme.surfaceMuted
    property bool forceWhiteIcon: false
    property int iconOffsetX: -5
    implicitWidth: 54
    implicitHeight: 54
    padding: 13
    hoverEnabled: false
    contentItem: Item {
        width: root.availableWidth
        height: root.availableHeight
        implicitWidth: 24
        implicitHeight: 24
        Image {
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: root.iconOffsetX
            width: 24
            height: 24
            source: Theme.darkMode || root.forceWhiteIcon ? root.iconSource.replace(/\.svg$/, "-white.svg") : root.iconSource
            sourceSize: Qt.size(24, 24)
            fillMode: Image.PreserveAspectFit
        }
    }
    background: Rectangle {
        radius: 12
        color: root.down ? Theme.border : root.backgroundColor
    }
    ToolTip.visible: false
}
