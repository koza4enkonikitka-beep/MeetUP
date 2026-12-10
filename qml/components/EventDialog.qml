import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import MeetUP

Dialog {
    id: root
    property string eventId: ""
    modal: true
    title: eventId.length ? "Редактировать мероприятие" : "Новое мероприятие"
    standardButtons: Dialog.NoButton
    anchors.centerIn: parent
    width: Math.min(450, parent.width - 32)
    padding: 22

    function openFor(data) {
        eventId = data && data.id ? data.id : ""
        nameField.text = data && data.name ? data.name : ""
        venueField.text = data && data.venue ? data.venue : ""
        dateField.text = data && data.date ? data.date : Qt.formatDateTime(new Date(), "dd.MM.yyyy")
        timeField.text = data && data.time ? data.time : "12:00"
        templateBox.currentIndex = data && data.ticketTemplate !== undefined ? data.ticketTemplate : 0
        errorText.text = ""
        open()
        nameField.forceActiveFocus()
    }

    FileDialog {
        id: templatePicker
        title: "Выберите изображение шаблона билета"
        nameFilters: ["Изображения (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: {
            const name = app.importTicketTemplate(selectedFile.toString().replace(/^file:\/\//, ""))
            const pos = app.customTemplates.indexOf(name)
            if (pos >= 0)
                templateBox.currentIndex = 3 + pos
        }
    }

    contentItem: ColumnLayout {
        spacing: 14
        Text {
            text: root.title
            color: Theme.text
            font.pixelSize: 22
            font.weight: Font.DemiBold
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }
        TextField {
            id: nameField
            Layout.fillWidth: true
            placeholderText: "Название мероприятия"
            maximumLength: 120
            selectByMouse: true
        }
        TextField {
            id: venueField
            Layout.fillWidth: true
            placeholderText: "Место проведения"
            maximumLength: 180
            selectByMouse: true
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            TextField {
                id: dateField
                Layout.fillWidth: true
                placeholderText: "ДД.ММ.ГГГГ"
                validator: RegularExpressionValidator { regularExpression: /[0-9.]{0,10}/ }
            }
            TextField {
                id: timeField
                Layout.preferredWidth: 105
                placeholderText: "ЧЧ:ММ"
                validator: RegularExpressionValidator { regularExpression: /[0-9:]{0,5}/ }
            }
        }
        Text { text: "Шаблон билета"; color: Theme.textMuted; font.pixelSize: 13 }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ComboBox {
                id: templateBox
                Layout.fillWidth: true
                model: ["Светлый", "Тёмный", "Яркий билет"].concat(app.customTemplates)
            }
            AppButton {
                text: "Импорт"
                primary: false
                Layout.preferredWidth: 110
                ToolTip.text: "Импорт своего шаблона (картинка)"
                onClicked: templatePicker.open()
            }
        }
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 210
            clip: true
            Rectangle {
                anchors.fill: parent
                radius: 14
                color: Theme.surfaceMuted
                border.color: Theme.border
                border.width: 1
            }
            TicketCard {
                anchors.top: parent.top
                anchors.topMargin: 10
                anchors.horizontalCenter: parent.horizontalCenter
                transformOrigin: Item.Top
                scale: 0.36
                eventData: ({
                    name: nameField.text.length ? nameField.text : "Название мероприятия",
                    venue: venueField.text,
                    startAt: dateField.text + "  " + timeField.text,
                    code: "ABCD-1234",
                    ticketTemplate: templateBox.currentIndex
                })
                guestData: ({ fullName: "ФИО гостя", qr: "" })
            }
        }
        Text {
            id: errorText
            visible: text.length > 0
            color: Theme.danger
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            AppButton {
                text: "Отмена"
                primary: false
                Layout.fillWidth: true
                onClicked: root.close()
            }
            AppButton {
                text: "Сохранить"
                Layout.fillWidth: true
                onClicked: {
                    const iso = app.toIsoDateTime(dateField.text, timeField.text)
                    if (iso.length === 0) {
                        errorText.text = "Проверьте дату и время: ДД.ММ.ГГГГ и ЧЧ:ММ."
                        return
                    }
                    if (app.saveEvent(root.eventId, nameField.text, venueField.text, iso, templateBox.currentIndex))
                        root.close()
                    else
                        errorText.text = app.lastError()
                }
            }
        }
    }
}
