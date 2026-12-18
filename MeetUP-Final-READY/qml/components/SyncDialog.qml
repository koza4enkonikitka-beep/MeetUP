import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MeetUP

Dialog {
    id: root
    property bool showYandexSettings: false
    modal: true
    standardButtons: Dialog.NoButton
    anchors.centerIn: parent
    width: Math.min(460, parent.width - 28)
    padding: 22

    contentItem: ColumnLayout {
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Text {
                text: "Google Таблицы"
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
            text: "Таблица хранит мероприятия и гостей. Валидатор по коду получает только открытые данные (название, место, время) без статистики и списка гостей."
            color: Theme.textMuted
            font.pixelSize: 13
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        TextField {
            visible: !app.sheets.managedScript
            id: urlField
            Layout.fillWidth: true
            placeholderText: "URL веб-приложения Apps Script"
            text: app.sheets.scriptUrl
            selectByMouse: true
            onEditingFinished: app.sheets.scriptUrl = text
        }
        Text {
            text: app.sheets.connected
                  ? "Общая база подключена. Публикуйте свои мероприятия, а коды передайте валидаторам."
                  : "Войдите через Google или Яндекс, чтобы публиковать мероприятия."
            color: Theme.textMuted
            font.pixelSize: 13
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Text {
            visible: app.sheets.connected && app.sheets.accountEmail.length > 0
            text: "Аккаунт (" + (app.sheets.accountProvider === "yandex" ? "Яндекс" : "Google") + "): " + app.sheets.accountEmail
            color: Theme.textMuted
            font.pixelSize: 13
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        AppButton {
            visible: app.unlocked && app.sheets.connected
            text: app.sheets.busy ? "Публикация…" : "Опубликовать / обновить мои мероприятия"
            enabled: !app.sheets.busy
            Layout.fillWidth: true
            onClicked: {
                if (!app.sheets.managedScript)
                    app.sheets.scriptUrl = urlField.text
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
            visible: !app.sheets.connected
            text: app.sheets.busy ? "Ожидание входа…" : "Войти через Google"
            primary: false
            enabled: !app.sheets.busy
            Layout.fillWidth: true
            onClicked: app.sheets.connectGoogle()
        }
        AppButton {
            visible: !app.sheets.connected
            text: app.sheets.busy ? "Ожидание входа…" : "Войти через Яндекс"
            primary: false
            enabled: !app.sheets.busy
            Layout.fillWidth: true
            onClicked: {
                if (!app.sheets.managedYandex) {
                    if (root.showYandexSettings) {
                        app.sheets.yandexClientId = yandexIdField.text
                        app.sheets.yandexClientSecret = yandexSecretField.text
                    }
                    if (app.sheets.yandexClientId.length === 0 || app.sheets.yandexClientSecret.length === 0)
                        root.showYandexSettings = true
                }
                app.sheets.connectYandex()
            }
        }
        ColumnLayout {
            visible: !app.sheets.connected && !app.sheets.managedYandex && root.showYandexSettings
            Layout.fillWidth: true
            spacing: 8
            Text {
                text: "Callback URI для oauth.yandex.ru (скопируйте точно):"
                color: Theme.textMuted
                font.pixelSize: 11
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            TextField {
                Layout.fillWidth: true
                readOnly: true
                selectByMouse: true
                text: app.sheets.yandexRedirectUri
                font.pixelSize: 11
            }
            TextField {
                id: yandexIdField
                Layout.fillWidth: true
                placeholderText: "Yandex Client ID"
                text: app.sheets.yandexClientId
                selectByMouse: true
                onEditingFinished: app.sheets.yandexClientId = text
            }
            TextField {
                id: yandexSecretField
                Layout.fillWidth: true
                placeholderText: "Yandex Client Secret"
                echoMode: TextInput.Password
                text: app.sheets.yandexClientSecret
                selectByMouse: true
                onEditingFinished: app.sheets.yandexClientSecret = text
            }
        }
        AppButton {
            visible: app.sheets.connected
            text: "Отключить аккаунт"
            primary: false
            enabled: !app.sheets.busy
            Layout.fillWidth: true
            onClicked: app.sheets.disconnectGoogle()
        }
        AppButton {
            text: "Закрыть"
            primary: false
            Layout.fillWidth: true
            onClicked: root.close()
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
