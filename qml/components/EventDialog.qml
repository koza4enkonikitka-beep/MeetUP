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
        const template = data && data.ticketTemplate !== undefined ? data.ticketTemplate : 0
        templateBox.currentIndex = template === -1 ? templateBox.count - 1 : template
        errorText.text = ""
        open()
    }

    Dialog {
        id: templateHelp
        modal: true
        anchors.centerIn: parent
        width: Math.min(430, parent.width - 32)
        padding: 20
        standardButtons: Dialog.NoButton
        contentItem: ColumnLayout {
            spacing: 13
            Text {
                text: "Импорт шаблона билета"
                color: Theme.text
                font.pixelSize: 23
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Text {
                text: "Подойдёт изображение PNG, JPG, JPEG или WEBP любого размера и ориентации. Оно заполнит фон билета; выступающие за края части будут обрезаны."
                color: Theme.textMuted
                font.pixelSize: 13
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Text {
                text: "Специальные метки не нужны. MeetUP автоматически размещает данные поверх фона в соответствии с выбранным макетом. Оставьте эти зоны свободными от важных элементов рисунка."
                color: Theme.textMuted
                font.pixelSize: 13
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            ComboBox {
                id: layoutBox
                Layout.fillWidth: true
                model: ["Стандартный: QR по центру", "Информация слева, QR справа"]
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 155
                radius: 12
                color: "#FFFFFF"
                border.color: Theme.border
                border.width: 1
                Column {
                    visible: layoutBox.currentIndex === 0
                    anchors.centerIn: parent
                    width: parent.width - 28
                    spacing: 7
                    Rectangle {
                        width: parent.width
                        height: 34
                        radius: 7
                        color: "#EEF0F6"
                        Text { anchors.centerIn: parent; text: "Название, место и дата"; color: "#17202A"; font.pixelSize: 12 }
                    }
                    Rectangle {
                        width: 66
                        height: 66
                        anchors.horizontalCenter: parent.horizontalCenter
                        radius: 7
                        color: "#EEF0F6"
                        Text { anchors.centerIn: parent; text: "QR"; color: "#17202A"; font.pixelSize: 16; font.weight: Font.DemiBold }
                    }
                    Rectangle {
                        width: parent.width
                        height: 32
                        radius: 7
                        color: "#EEF0F6"
                        Text { anchors.centerIn: parent; text: "ФИО гостя"; color: "#17202A"; font.pixelSize: 12 }
                    }
                }
                Row {
                    visible: layoutBox.currentIndex === 1
                    anchors.centerIn: parent
                    width: parent.width - 28
                    height: 110
                    spacing: 12
                    Column {
                        width: parent.width - 112
                        height: parent.height
                        spacing: 10
                        Rectangle {
                            width: parent.width
                            height: 50
                            radius: 7
                            color: "#EEF0F6"
                            Text { anchors.centerIn: parent; text: "Название, место и дата"; color: "#17202A"; font.pixelSize: 11 }
                        }
                        Rectangle {
                            width: parent.width
                            height: 50
                            radius: 7
                            color: "#EEF0F6"
                            Text { anchors.centerIn: parent; text: "ФИО гостя"; color: "#17202A"; font.pixelSize: 12 }
                        }
                    }
                    Rectangle {
                        width: 100
                        height: 100
                        anchors.verticalCenter: parent.verticalCenter
                        radius: 7
                        color: "#EEF0F6"
                        Text { anchors.centerIn: parent; text: "QR"; color: "#17202A"; font.pixelSize: 16; font.weight: Font.DemiBold }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                AppButton {
                    text: "Отмена"
                    primary: false
                    Layout.fillWidth: true
                    onClicked: templateHelp.close()
                }
                AppButton {
                    text: "Импорт"
                    Layout.fillWidth: true
                    onClicked: {
                        templateHelp.close()
                        templatePicker.open()
                    }
                }
            }
        }
    }

    FileDialog {
        id: templateSaver
        title: "Сохранить шаблон билета"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "png"
        nameFilters: ["PNG изображение (*.png)"]
        onAccepted: {
            const target = selectedFile.toString()
            ticketPreview.grabToImage(function(result) {
                app.exportTicketImage(target, result.image)
            })
        }
    }

    FileDialog {
        id: templatePicker
        title: "Выберите изображение шаблона билета"
        nameFilters: ["Изображения (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: {
            const name = app.importTicketTemplate(selectedFile.toString().replace(/^file:\/\//, ""), layoutBox.currentIndex)
            const pos = app.customTemplates.indexOf(name)

            if (pos >= 0)
                templateBox.currentIndex = 2 + pos
        }
    }

    contentItem: ColumnLayout {
        spacing: 14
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
                model: ["Тёмный", "Яркий билет"].concat(app.customTemplates, ["QR справа"])
            }
            ColumnLayout {
                spacing: 6
                Layout.preferredWidth: 145
                AppButton {
                    text: "Скачать шаблон"
                    primary: false
                    implicitHeight: 38
                    font.pixelSize: 12
                    Layout.fillWidth: true
                    onClicked: templateSaver.open()
                }
                AppButton {
                    text: "Импорт"
                    primary: false
                    implicitHeight: 38
                    font.pixelSize: 12
                    Layout.fillWidth: true
                    ToolTip.text: "Импорт своего шаблона (картинка)"
                    onClicked: templateHelp.open()
                }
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
                id: ticketPreview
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
                    ticketTemplate: templateBox.currentIndex === templateBox.count - 1 ? -1 : templateBox.currentIndex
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
                    const template = templateBox.currentIndex === templateBox.count - 1 ? -1 : templateBox.currentIndex
                    if (app.saveEvent(root.eventId, nameField.text, venueField.text, iso, template))
                        root.close()
                    else
                        errorText.text = app.lastError()
                }
            }
        }
    }
}
