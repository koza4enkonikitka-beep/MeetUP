import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MeetUP
import "../components"

Page {
    id: root
    background: Rectangle { color: Theme.background }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 18
            spacing: 10
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text { text: "MeetUP"; color: Theme.text; font.pixelSize: 28; font.weight: Font.Bold }
                Text { text: "Мероприятия и гости"; color: Theme.textMuted; font.pixelSize: 13 }
            }
            AppButton {
                text: Theme.darkMode ? "Светлая" : "Тёмная"
                primary: false
                implicitWidth: 88
                implicitHeight: 54
                padding: 8
                font.pixelSize: 13
                ToolTip.text: Theme.darkMode ? "Включить светлую тему" : "Включить тёмную тему"
                onClicked: Theme.darkMode = !Theme.darkMode
            }
            IconButton {
                iconSource: "qrc:/qt/qml/MeetUP/assets/icons/cloud.svg"
                ToolTip.text: "Google Drive"
                onClicked: syncDialog.open()
            }
            IconButton {
                iconSource: "qrc:/qt/qml/MeetUP/assets/icons/scanner.svg"
                ToolTip.text: "Валидатор"
                onClicked: app.stackView.push(Qt.resolvedUrl("ValidatorPage.qml"))
            }
        }
        ListView {
            id: eventList
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            clip: true
            spacing: 12
            model: app.eventModel
            header: Item { width: 1; height: 2 }
            footer: Item { width: 1; height: 18 }
            delegate: Rectangle {
                id: eventCard
                width: eventList.width
                height: 150
                radius: 18
                color: Theme.surface
                border.color: Theme.border
                border.width: 1
                MouseArea {
                    anchors.fill: parent
                    onClicked: app.stackView.push(Qt.resolvedUrl("EventDetailsPage.qml"), {"eventId": eventId})
                }
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: name
                            color: Theme.text
                            font.pixelSize: 19
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                        AppButton {
                            text: "Изменить"
                            primary: false
                            implicitHeight: 38
                            Layout.preferredWidth: 86
                            padding: 7
                            font.pixelSize: 12
                            onClicked: eventDialog.openFor(app.eventById(eventId))
                        }
                        AppButton {
                            text: "Удалить"
                            primary: false
                            danger: true
                            implicitHeight: 38
                            Layout.preferredWidth: 78
                            padding: 7
                            font.pixelSize: 12
                            onClicked: { confirmDelete.eventId = eventId; confirmDelete.open() }
                        }
                    }
                    Text { text: venue; color: Theme.textMuted; font.pixelSize: 14; elide: Text.ElideRight; Layout.fillWidth: true }
                    RowLayout {
                        Layout.fillWidth: true
                        Text { text: startAt; color: Theme.primary; font.pixelSize: 14; font.weight: Font.Medium; Layout.fillWidth: true }
                        Text { text: guestCount + " гостей  ·  " + insideCount + " внутри"; color: Theme.textMuted; font.pixelSize: 12 }
                    }
                    Text { text: "Код  " + code; color: Theme.textMuted; font.pixelSize: 11; font.letterSpacing: 1 }
                }
            }
            Text {
                anchors.centerIn: parent
                visible: eventList.count === 0
                text: "Пока нет мероприятий\nСоздайте первое кнопкой ниже"
                color: Theme.textMuted
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 15
                lineHeight: 1.4
            }
        }
        AppButton {
            text: "Создать мероприятие"
            Layout.fillWidth: true
            Layout.margins: 18
            onClicked: eventDialog.openFor(null)
        }
    }

    EventDialog { id: eventDialog }
    SyncDialog { id: syncDialog }
    Dialog {
        id: confirmDelete
        property string eventId: ""
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.NoButton
        width: Math.min(390, parent.width - 32)
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: "Удалить мероприятие?"; color: Theme.text; font.pixelSize: 21; font.weight: Font.DemiBold }
            Text { text: "Вместе с ним будут удалены все гости и их статистика."; color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true
                AppButton { text: "Отмена"; primary: false; Layout.fillWidth: true; onClicked: confirmDelete.close() }
                AppButton {
                    text: "Удалить"; danger: true; Layout.fillWidth: true
                    onClicked: { app.deleteEvent(confirmDelete.eventId); confirmDelete.close() }
                }
            }
        }
    }
}
