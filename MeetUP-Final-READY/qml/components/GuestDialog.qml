import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MeetUP

Dialog {
    id: root
    property string guestId: ""
    property string eventId: ""
    modal: true
    standardButtons: Dialog.NoButton
    anchors.centerIn: parent
    width: Math.min(430, parent.width - 32)
    padding: 22

    function openFor(data, currentEventId) {
        guestId = data && data.id ? data.id : ""
        eventId = currentEventId
        nameField.text = data && data.fullName ? data.fullName : ""
        commentField.text = data && data.comment ? data.comment : ""
        errorText.text = ""
        open()
    }

    contentItem: ColumnLayout {
        spacing: 14
        Text {
            text: root.guestId.length ? "Редактировать гостя" : "Добавить гостя"
            color: Theme.text
            font.pixelSize: 22
            font.weight: Font.DemiBold
        }
        TextField {
            id: nameField
            Layout.fillWidth: true
            placeholderText: "ФИО гостя"
            maximumLength: 140
            selectByMouse: true
        }
        TextField {
            id: commentField
            Layout.fillWidth: true
            Layout.preferredHeight: 44
            placeholderText: "Комментарий (для тёзок обязателен)"
            maximumLength: 180
            selectByMouse: true
            font.pixelSize: 13
        }
        Text {
            text: "При совпадении ФИО добавьте разный комментарий (например, телефон или компанию), чтобы различать гостей."
            color: Theme.textMuted
            font.pixelSize: 11
            wrapMode: Text.Wrap
            Layout.fillWidth: true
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
            AppButton { text: "Отмена"; primary: false; Layout.fillWidth: true; onClicked: root.close() }
            AppButton {
                text: "Сохранить"
                Layout.fillWidth: true
                onClicked: {
                    if (app.saveGuest(root.guestId, root.eventId, nameField.text, commentField.text))
                        root.close()
                    else
                        errorText.text = app.lastError()
                }
            }
        }
    }
}
