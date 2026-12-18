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
        if (template === -1)
            templateBox.currentIndex = 1
        else if (template >= 2 && (template - 2) < app.customTemplates.length)
            templateBox.currentIndex = 2 + (template - 2)
        else
            templateBox.currentIndex = 0
        errorText.text = ""
        open()
    }

    function selectedTemplateIndex() {
        if (templateBox.currentIndex === 1)
            return -1
        if (templateBox.currentIndex >= 2)
            return templateBox.currentIndex
        return 0
    }

    Dialog {
        id: templateHelp
        modal: true
        anchors.centerIn: parent
        width: Math.min(440, root.parent.width - 28)
        height: Math.min(640, root.parent.height - 32)
        padding: 18
        standardButtons: Dialog.NoButton
        contentItem: ColumnLayout {
            spacing: 12
            Text {
                text: "Импорт шаблона билета"
                color: Theme.text
                font.pixelSize: 20
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            ScrollView {
                id: helpScroll
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                contentWidth: availableWidth
                ColumnLayout {
                    width: helpScroll.availableWidth
                    spacing: 10
                    Text {
                        text: "1. Что загружать"
                        color: Theme.text
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        Layout.fillWidth: true
                    }
                    Text {
                        text: "Готовый макет билета (PNG, JPG, JPEG или WEBP), где уже нанесены название, дата, место и оформление. MeetUP не добавляет текст поверх картинки — накладывается только QR-код гостя."
                        color: Theme.textMuted
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Text {
                        text: "2. Выберите зону под QR и пропорции"
                        color: Theme.text
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        Layout.fillWidth: true
                    }
                    ComboBox {
                        id: layoutBox
                        Layout.fillWidth: true
                        model: ["QR по центру (вертикальный)", "QR справа (горизонтальный)"]
                    }
                    Text {
                        text: layoutBox.currentIndex === 0
                              ? "Формат: 340×540 px (или кратно, например 680×1080 px, пропорция ~2:3). Оставьте свободным квадрат по центру (около 220×220 px в масштабе макета)."
                              : "Формат: 540×280 px (или кратно, например 1080×560 px, пропорция ~2:1). Оставьте свободную зону справа (около 168×168 px с отступом 24 px от правого края)."
                        color: Theme.textMuted
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 136
                        radius: 12
                        color: "#FFFFFF"
                        border.color: Theme.border
                        border.width: 1
                        Rectangle {
                            visible: layoutBox.currentIndex === 0
                            width: 68
                            height: 108
                            anchors.centerIn: parent
                            radius: 8
                            color: "#F8FAFC"
                            border.color: "#CBD5E1"
                            border.width: 1
                            Rectangle {
                                width: 44
                                height: 44
                                anchors.centerIn: parent
                                radius: 6
                                color: "#E0E7FF"
                                Text { anchors.centerIn: parent; text: "QR"; color: "#312E81"; font.pixelSize: 13; font.weight: Font.DemiBold }
                            }
                        }
                        Rectangle {
                            visible: layoutBox.currentIndex === 1
                            width: 216
                            height: 112
                            anchors.centerIn: parent
                            radius: 8
                            color: "#F8FAFC"
                            border.color: "#CBD5E1"
                            border.width: 1
                            Text {
                                anchors.left: parent.left
                                anchors.leftMargin: 16
                                anchors.verticalCenter: parent.verticalCenter
                                width: 100
                                text: "Ваш текст\nи дизайн"
                                color: "#64748B"
                                font.pixelSize: 11
                                wrapMode: Text.Wrap
                            }
                            Rectangle {
                                width: 66
                                height: 66
                                anchors.verticalCenter: parent.verticalCenter
                                anchors.right: parent.right
                                anchors.rightMargin: 10
                                radius: 6
                                color: "#E0E7FF"
                                Text { anchors.centerIn: parent; text: "QR"; color: "#312E81"; font.pixelSize: 14; font.weight: Font.DemiBold }
                            }
                        }
                    }
                    Text {
                        text: "Если пропорции картинки отличаются, выступающие края будут равномерно обрезаны."
                        color: Theme.textMuted
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Text {
                        text: "3. Куда сохраняется файл"
                        color: Theme.text
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        Layout.fillWidth: true
                    }
                    Text {
                        text: "Изображение копируется во внутреннюю папку шаблонов MeetUP — исходный файл на устройстве можно перемещать или удалять. Добавленный шаблон сразу появится в списке «Фон билета»."
                        color: Theme.textMuted
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Text {
                        text: "4. Что дальше"
                        color: Theme.text
                        font.pixelSize: 13
                        font.weight: Font.DemiBold
                        Layout.fillWidth: true
                    }
                    Text {
                        text: "Сохраните мероприятие, добавьте гостей и нажмите на нужного гостя — программа автоматически подставит его QR-код в выбранную зону. Кнопка «Отправить» сохраняет готовый PNG."
                        color: Theme.textMuted
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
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
                    text: "Выбрать файл"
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
        id: templatePicker
        title: "Выберите изображение шаблона билета"
        nameFilters: ["Изображения (*.png *.jpg *.jpeg *.webp)"]
        onAccepted: {
            const name = app.importTicketTemplate(selectedFile.toString(), layoutBox.currentIndex)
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
        Text { text: "Фон билета (поверх накладывается только QR)"; color: Theme.textMuted; font.pixelSize: 13 }
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            ComboBox {
                id: templateBox
                Layout.fillWidth: true
                model: ["Без фона (QR по центру)", "Без фона (QR справа)"].concat(app.customTemplates)
            }
            AppButton {
                text: "Загрузить"
                primary: false
                implicitHeight: 42
                Layout.preferredWidth: 120
                font.pixelSize: 13
                onClicked: templateHelp.open()
            }
        }
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 205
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
                anchors.centerIn: parent
                scale: Math.min((parent.width - 20) / width, (parent.height - 20) / height)
                eventData: ({ ticketTemplate: root.selectedTemplateIndex() })
                guestData: ({ qr: "MEETUP-PREVIEW" })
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
                    if (app.saveEvent(root.eventId, nameField.text, venueField.text, iso, root.selectedTemplateIndex()))
                        root.close()
                    else
                        errorText.text = app.lastError()
                }
            }
        }
    }
}
