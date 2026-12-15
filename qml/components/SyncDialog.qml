import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MeetUP

Dialog {
    id: root
    modal: true
    standardButtons: Dialog.NoButton
    anchors.centerIn: parent
    width: Math.min(460, parent.width - 28)
    padding: 22

    contentItem: ColumnLayout {
        spacing: 14
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                text: "Google Таблицы (Apps Script)"
                color: Theme.text
                font.pixelSize: 21
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            AppButton {
                visible: app.hasLocalDatabase && app.unlocked
                enabled: !app.sheets.busy
                text: "Сбросить БД"
                primary: false
                danger: true
                implicitHeight: 40
                padding: 10
                font.pixelSize: 12
                onClicked: resetConfirm.open()
            }
        }
        Text {
            text: "Таблица хранит мероприятия и гостей. Валидатор по UUID получает только открытые данные (название, место, время) без статистики и списка гостей."
            color: Theme.textMuted
            font.pixelSize: 13
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        TextField {
            id: urlField
            Layout.fillWidth: true
            placeholderText: "URL веб-приложения Apps Script"
            text: app.sheets.scriptUrl
            selectByMouse: true
            onEditingFinished: app.sheets.scriptUrl = text
        }
        TextField {
            id: keyField
            visible: app.unlocked
            Layout.fillWidth: true
            placeholderText: "Ключ создателя (ADMIN_KEY)"
            text: app.sheets.adminKey
            echoMode: TextInput.Password
            selectByMouse: true
            onEditingFinished: app.sheets.adminKey = text
        }
        AppButton {
            visible: app.unlocked
            text: app.sheets.busy ? "Синхронизация…" : "Синхронизировать с Таблицей"
            enabled: !app.sheets.busy
            Layout.fillWidth: true
            onClicked: {
                app.sheets.scriptUrl = urlField.text
                app.sheets.adminKey = keyField.text
                app.sheets.sync()
            }
        }
        Text {
            text: app.sheets.status
            visible: text.length > 0
            color: Theme.textMuted
            font.pixelSize: 12
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        BusyIndicator { visible: app.sheets.busy; running: visible; Layout.alignment: Qt.AlignHCenter }
        AppButton {
            text: "Сохранить и закрыть"
            primary: false
            Layout.fillWidth: true
            onClicked: {
                app.sheets.scriptUrl = urlField.text
                if (app.unlocked) app.sheets.adminKey = keyField.text
                root.close()
            }
        }
    }

    Dialog {
        id: resetConfirm
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.NoButton
        width: Math.min(390, root.width - 32)
        contentItem: ColumnLayout {
            spacing: 16
            Text { text: "Сбросить локальную базу?"; color: Theme.text; font.pixelSize: 20; font.weight: Font.DemiBold }
            Text { text: "Локальная база и парольная фраза будут удалены. Данные в Google Таблице останутся."; color: Theme.textMuted; wrapMode: Text.Wrap; Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true
                spacing: 10
                AppButton { text: "Отмена"; primary: false; Layout.fillWidth: true; onClicked: resetConfirm.close() }
                AppButton {
                    text: "Удалить всё"
                    danger: true
                    Layout.fillWidth: true
                    onClicked: { app.resetDatabase(); resetConfirm.close(); root.close() }
                }
            }
        }
    }
}
