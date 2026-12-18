import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MeetUP
import "../components"

Page {
    id: root
    background: Rectangle { color: Theme.background }
    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(410, parent.width - 40)
        spacing: 16
        Rectangle {
            width: 68
            height: 68
            radius: 22
            color: Theme.primary
            Layout.alignment: Qt.AlignHCenter
            Text {
                anchors.centerIn: parent
                text: "M"
                color: "#FFFFFF"
                font.pixelSize: 36
                font.weight: Font.Bold
            }
        }
        Text {
            text: "MeetUP"
            color: Theme.text
            font.pixelSize: 34
            font.weight: Font.Bold
            horizontalAlignment: Text.AlignHCenter
            Layout.fillWidth: true
        }
        Text {
            text: app.hasLocalDatabase ? "Введите парольную фразу, чтобы открыть зашифрованную базу."
                : "Создание локальной базы без облака. Парольная фраза сгенерирована автоматически — она показана ниже, запишите её."
            color: Theme.textMuted
            font.pixelSize: 14
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            Layout.bottomMargin: 8
        }
        TextField {
            id: passwordField
            Layout.fillWidth: true
            placeholderText: "Парольная фраза (минимум 8 символов)"
            echoMode: app.hasLocalDatabase ? TextInput.Password : TextInput.Normal
            selectByMouse: true
            onAccepted: openButton.clicked()
        }
        TextField {
            id: confirmField
            visible: false
            Layout.fillWidth: true
        }
        Text {
            id: errorText
            visible: text.length > 0
            color: Theme.danger
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        AppButton {
            id: openButton
            text: app.hasLocalDatabase ? "Открыть базу" : "Создать базу"
            Layout.fillWidth: true
            onClicked: {
                if (app.hasLocalDatabase) {
                    if (!app.unlock(passwordField.text, true))
                        errorText.text = app.lastError()
                    else
                        passwordField.text = ""
                } else {
                    if (!app.unlock(passwordField.text, true))
                        errorText.text = app.lastError()
                }
            }
        }
        Rectangle {
            visible: !app.hasLocalDatabase
            Layout.fillWidth: true
            implicitHeight: phraseColumn.implicitHeight + 24
            radius: 14
            color: Theme.surfaceMuted
            border.color: Theme.border
            border.width: 1
            ColumnLayout {
                id: phraseColumn
                anchors.fill: parent
                anchors.margins: 12
                spacing: 8
                Text {
                    text: "Ваша парольная фраза (запишите её):"
                    color: Theme.textMuted
                    font.pixelSize: 12
                    Layout.fillWidth: true
                }
                Text {
                    text: passwordField.text
                    color: Theme.text
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                    font.letterSpacing: 1
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                }
                AppButton {
                    text: "Сгенерировать другую"
                    primary: false
                    Layout.fillWidth: true
                    onClicked: passwordField.text = app.generatePassphrase()
                }
                Text {
                    text: "На этом устройстве фраза будет запомнена — при следующих запусках список мероприятий откроется сразу."
                    color: Theme.textMuted
                    font.pixelSize: 11
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: valCol.implicitHeight + 22
            radius: 14
            color: Theme.surface
            border.color: Theme.border
            border.width: 1
            ColumnLayout {
                id: valCol
                anchors.fill: parent
                anchors.margins: 11
                spacing: 8
                Text {
                    text: "Вход валидатора по коду мероприятия"
                    color: Theme.textMuted
                    font.pixelSize: 12
                    Layout.fillWidth: true
                }
                TextField {
                    id: validatorCodeField
                    Layout.fillWidth: true
                    placeholderText: "8-значный код мероприятия"
                    maximumLength: 8
                    font.capitalization: Font.AllUppercase
                    selectByMouse: true
                    onAccepted: joinValidatorBtn.clicked()
                }
                AppButton {
                    id: joinValidatorBtn
                    text: app.sheets.busy ? "Проверка…" : "Войти как валидатор"
                    primary: false
                    enabled: !app.sheets.busy && validatorCodeField.text.trim().length === 8
                    Layout.fillWidth: true
                    onClicked: app.sheets.joinAsValidator(validatorCodeField.text.trim().toUpperCase())
                }
            }
        }
        AppButton {
            text: "Настройки Google Таблиц"
            primary: false
            iconSource: "qrc:/qt/qml/MeetUP/assets/icons/cloud.svg"
            Layout.fillWidth: true
            onClicked: syncDialog.open()
        }
        AppButton {
            visible: app.hasLocalDatabase
            text: "Сбросить базу и начать заново"
            primary: false
            Layout.fillWidth: true
            onClicked: resetConfirm.open()
        }
        Dialog {
            id: resetConfirm
            modal: true
            anchors.centerIn: parent
            standardButtons: Dialog.NoButton
            width: Math.min(360, parent.width - 40)
            title: "Сброс базы"
            ColumnLayout {
                anchors.fill: parent
                spacing: 12
                Text {
                    text: "Будут удалены все мероприятия, гости и статистика на этом устройстве, а также запомненная парольная фраза. Уже опубликованные данные в Google Таблице останутся."
                    color: Theme.text
                    font.pixelSize: 14
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    AppButton { text: "Отмена"; primary: false; Layout.fillWidth: true; onClicked: resetConfirm.close() }
                    AppButton {
                        text: "Удалить всё"
                        Layout.fillWidth: true
                        onClicked: {
                            resetConfirm.close()
                            if (app.resetDatabase())
                                passwordField.text = app.generatePassphrase()
                            else
                                errorText.text = app.lastError().length ? app.lastError() : "Не удалось удалить файл базы."
                        }
                    }
                }
            }
        }
        Text {
            text: "Без парольной фразы восстановить локальные данные невозможно. На этом устройстве она хранится в настройках приложения и никуда не отправляется."
            color: Theme.textMuted
            font.pixelSize: 11
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
    }
    SyncDialog { id: syncDialog }
    Component.onCompleted: {
        if (!app.hasLocalDatabase)
            passwordField.text = app.generatePassphrase()
    }
}

