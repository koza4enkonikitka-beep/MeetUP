import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MeetUP

SwipeDelegate {
    id: root
    width: ListView.view ? ListView.view.width : 360
    implicitHeight: 88
    padding: 0
    rightPadding: 0
    leftPadding: 0
    signal editRequested(string guestId)
    signal shareRequested(string guestId)
    signal deleteRequested(string guestId)
    signal ticketRequested(string guestId)
    onClicked: ticketRequested(guestId)

    contentItem: Rectangle {
        color: Theme.surface
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 14
            spacing: 12
            Rectangle {
                width: 42
                height: 42
                radius: 21
                color: status === 1 ? "#E8F7EE" : Theme.surfaceMuted
                Text {
                    anchors.centerIn: parent
                    text: fullName.length ? fullName.charAt(0).toUpperCase() : "?"
                    color: status === 1 ? Theme.success : Theme.textMuted
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 4
                Text {
                    text: fullName
                    color: Theme.text
                    font.pixelSize: 16
                    font.weight: Font.Medium
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Text {
                    text: comment.length ? comment : "Комментарий не указан"
                    color: Theme.textMuted
                    font.pixelSize: 12
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
            Rectangle {
                radius: 10
                color: status === 1 ? "#E8F7EE" : Theme.surfaceMuted
                implicitWidth: statusLabel.width + 16
                implicitHeight: 30
                Text {
                    id: statusLabel
                    anchors.centerIn: parent
                    text: statusText
                    color: status === 1 ? Theme.success : Theme.textMuted
                    font.pixelSize: 12
                    font.weight: Font.Medium
                }
            }
        }
    }
    background: Rectangle { color: Theme.surfaceMuted }

    swipe.right: Row {
        id: actions
        width: root.width / 2
        height: root.height
        anchors.right: parent.right
        spacing: 0
        IconButton {
            width: root.width / 6
            height: root.height
            iconSource: "qrc:/qt/qml/MeetUP/assets/icons/edit.svg"
            ToolTip.text: "Редактировать"
            onPressed: { root.swipe.close(); root.editRequested(guestId) }
        }
        IconButton {
            width: root.width / 6
            height: root.height
            iconSource: "qrc:/qt/qml/MeetUP/assets/icons/share.svg"
            ToolTip.text: "Отправить билет"
            onPressed: { root.swipe.close(); root.shareRequested(guestId) }
        }
        IconButton {
            width: root.width / 6
            height: root.height
            iconSource: "qrc:/qt/qml/MeetUP/assets/icons/delete.svg"
            iconOffsetX: -5
            backgroundColor: Theme.dangerSurface
            forceWhiteIcon: true
            ToolTip.text: "Удалить"
            onPressed: { root.swipe.close(); root.deleteRequested(guestId) }
        }
    }
}
