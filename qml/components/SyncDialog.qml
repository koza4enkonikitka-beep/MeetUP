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
                text: "Google Drive"
                color: Theme.text
                font.pixelSize: 23
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            AppButton {
                visible: app.hasLocalDatabase && app.unlocked
                enabled: !app.drive.busy
                text: "Сбросить БД"
                primary: false
                danger: true
                implicitHeight: 42
                padding: 10
                leftPadding: 10
                rightPadding: 10
                font.pixelSize: 12
                onClicked: resetConfirm.open()
            }
        }
        Text {
            text: "Drive хранит только зашифрованную базу. Парольная фраза и расшифрованные данные в облако не отправляются."
            color: Theme.textMuted
            font.pixelSize: 13
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        TextField {
            id: clientIdField
            visible: !app.drive.embeddedCredentials
            Layout.fillWidth: true
            placeholderText: "OAuth Client ID (Desktop app)"
            text: app.drive.clientId
            selectByMouse: true
            onEditingFinished: app.drive.clientId = text
        }
        TextField {
            id: clientSecretField
            visible: !app.drive.embeddedCredentials
            Layout.fillWidth: true
            placeholderText: "OAuth Client Secret"
            text: app.drive.clientSecret
            echoMode: TextInput.Password
            selectByMouse: true
            onEditingFinished: app.drive.clientSecret = text
        }
        TextField {
            visible: !app.drive.embeddedCredentials
            Layout.fillWidth: true
            placeholderText: "Redirect URI создаётся автоматически"
            text: app.drive.redirectUri
            readOnly: true
        }
        AppButton {
            visible: !app.drive.signedIn
            text: app.drive.busy ? "Ожидание входа…" : "Войти через Google"
            enabled: !app.drive.busy
            Layout.fillWidth: true
            onClicked: {
                app.drive.clientId = clientIdField.text
                app.drive.clientSecret = clientSecretField.text
                app.drive.signIn()
            }
        }
        AppButton {
            visible: !app.hasLocalDatabase && app.drive.signedIn
            text: "Скачать базу с Drive"
            enabled: !app.drive.busy
            Layout.fillWidth: true
            onClicked: app.drive.downloadFresh()
        }
        AppButton {
            visible: app.unlocked && app.drive.signedIn
            text: app.drive.busy ? "Синхронизация…" : "Синхронизировать"
            enabled: !app.drive.busy
            Layout.fillWidth: true
            onClicked: app.drive.sync()
        }
        ColumnLayout {
            visible: app.drive.conflict && app.unlocked
            spacing: 9
            Layout.fillWidth: true
            Text {
                text: "Изменились обе версии. Выберите источник — другая версия будет перезаписана."
                color: Theme.warning
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            AppButton {
                text: "Сохранить локальную версию"
                primary: false
                Layout.fillWidth: true
                onClicked: app.drive.forceUpload()
            }
            AppButton {
                text: "Взять версию с Drive"
                primary: false
                danger: true
                Layout.fillWidth: true
                onClicked: app.drive.forceDownload()
            }
        }
        AppButton {
            visible: app.drive.signedIn
            text: "Отключить Google"
            primary: false
            enabled: !app.drive.busy
            Layout.fillWidth: true
            onClicked: app.drive.signOut()
        }
        Text {
            id: statusText
            text: app.drive.status
            visible: text.length > 0
            color: Theme.textMuted
            font.pixelSize: 12
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        BusyIndicator { visible: app.drive.busy; running: visible; Layout.alignment: Qt.AlignHCenter }
        AppButton { text: "Закрыть"; primary: false; Layout.fillWidth: true; onClicked: root.close() }
    }

    Dialog {
        id: resetConfirm
        modal: true
        anchors.centerIn: parent
        standardButtons: Dialog.NoButton
        width: Math.min(390, root.width - 32)
        onOpened: resetErrorText.text = ""
        contentItem: ColumnLayout {
            spacing: 16
            Text {
                text: "Сбросить локальную базу?"
                color: Theme.text
                font.pixelSize: 21
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Text {
                text: "Все мероприятия, гости и статистика на этом устройстве будут удалены вместе с запомненной парольной фразой. Копия на Google Drive останется. После сброса откроется окно создания базы с новой фразой."
                color: Theme.textMuted
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Text {
                id: resetErrorText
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
                    onClicked: resetConfirm.close()
                }
                AppButton {
                    text: "Удалить всё"
                    danger: true
                    Layout.fillWidth: true
                    onClicked: {
                        if (app.resetDatabase()) {
                            resetConfirm.close()
                            root.close()
                        } else {
                            resetErrorText.text = app.lastError().length ? app.lastError() : "Не удалось удалить локальную базу."
                        }
                    }
                }
            }
        }
    }
}
