import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MeetUP
import "../components"

Page {
    id: root
    property string eventId: ""
    property var info: ({})
    background: Rectangle { color: Theme.background }
    Component.onCompleted: {
        app.selectEvent(eventId)
        info = app.eventById(eventId)
        app.sheets.refreshStats()
    }
    Timer {
        interval: 4000
        repeat: true
        running: root.StackView.status === StackView.Active && app.unlocked && app.sheets.connected
        onTriggered: app.sheets.refreshStats()
    }
    Connections {
        target: app.eventModel
        function onModelReset() { root.info = app.eventById(root.eventId) }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 14
            IconButton {
                iconSource: "qrc:/qt/qml/MeetUP/assets/icons/back.svg"
                ToolTip.text: "Назад"
                onClicked: app.stackView.pop()
            }
            Text {
                text: root.info.name || "Мероприятие"
                color: Theme.text
                font.pixelSize: 21
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            IconButton {
                visible: app.sheets.connected
                enabled: !app.sheets.busy
                iconSource: "qrc:/qt/qml/MeetUP/assets/icons/cloud.svg"
                ToolTip.text: "Обновить статистику"
                onClicked: app.sheets.pullStats()
            }
            IconButton {
                iconSource: "qrc:/qt/qml/MeetUP/assets/icons/edit.svg"
                ToolTip.text: "Редактировать"
                onClicked: eventDialog.openFor(root.info)
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            spacing: 9
            StatChip { title: "Вошло"; value: app.enteredCount; accent: Theme.success; Layout.fillWidth: true }
            StatChip { title: "Вышло"; value: app.exitedCount; accent: Theme.warning; Layout.fillWidth: true }
            StatChip { title: "Внутри"; value: app.insideCount; accent: Theme.primary; Layout.fillWidth: true }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.margins: 16
            radius: 14
            color: Theme.primarySoft
            implicitHeight: infoColumn.height + 24
            ColumnLayout {
                id: infoColumn
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.margins: 12
                spacing: 4
                Text { text: (root.info.venue || "") + "  ·  " + (root.info.startAt || ""); color: Theme.text; font.pixelSize: 13; wrapMode: Text.Wrap; Layout.fillWidth: true }
                Text { text: "Код мероприятия  " + (root.info.code || ""); color: Theme.primary; font.pixelSize: 12; font.weight: Font.Medium }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 18
            Layout.rightMargin: 18
            Text { text: "Гости"; color: Theme.text; font.pixelSize: 20; font.weight: Font.DemiBold; Layout.fillWidth: true }
            Text { text: "Свайп влево — действия"; color: Theme.textMuted; font.pixelSize: 11 }
        }
        ListView {
            id: guestList
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 8
            clip: true
            model: app.guestModel
            spacing: 2
            delegate: GuestDelegate {
                onEditRequested: function(id) { guestDialog.openFor(app.guestById(id), root.eventId) }
                onShareRequested: function(id) { ticketDialog.showGuest(id, true) }
                onDeleteRequested: function(id) { confirmDelete.guestId = id; confirmDelete.open() }
                onTicketRequested: function(id) { ticketDialog.showGuest(id, false) }
            }
            Text {
                anchors.centerIn: parent
                visible: guestList.count === 0
                text: "Список гостей пуст\nДобавьте первого гостя"
                color: Theme.textMuted
                horizontalAlignment: Text.AlignHCenter
                lineHeight: 1.4
            }
        }
        AppButton {
            text: "Добавить гостя"
            Layout.fillWidth: true
            Layout.margins: 16
            onClicked: guestDialog.openFor(null, root.eventId)
        }
    }

    EventDialog { id: eventDialog }
    GuestDialog { id: guestDialog }
    TicketDialog { id: ticketDialog }
    Dialog {
        id: confirmDelete
        property string guestId: ""
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.NoButton
        width: Math.min(390, parent.width - 32)
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: "Удалить гостя?"; color: Theme.text; font.pixelSize: 21; font.weight: Font.DemiBold }
            Text { text: "QR гостя перестанет быть действительным, статистика посещений будет удалена."; color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true
                AppButton { text: "Отмена"; primary: false; Layout.fillWidth: true; onClicked: confirmDelete.close() }
                AppButton {
                    text: "Удалить"; danger: true; Layout.fillWidth: true
                    onClicked: { app.deleteGuest(confirmDelete.guestId); confirmDelete.close() }
                }
            }
        }
    }
}

