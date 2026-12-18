import QtQuick
import QtQuick.Controls
import MeetUP

Button {
    id: root
    property string iconSource: ""
    property color backgroundColor: Theme.surfaceMuted
    property bool forceWhiteIcon: false
    implicitWidth: 54
    implicitHeight: 54
    padding: 0
    hoverEnabled: false
    contentItem: Item {}
    background: Rectangle {
        radius: 12
        color: root.down ? Theme.border : root.backgroundColor
        Image {
            anchors.centerIn: parent
            width: 24
            height: 24
            source: Theme.darkMode || root.forceWhiteIcon ? root.iconSource.replace(/\.svg$/, "-white.svg") : root.iconSource
            sourceSize: Qt.size(24, 24)
            fillMode: Image.PreserveAspectFit
        }
    }
    ToolTip.visible: false
}

