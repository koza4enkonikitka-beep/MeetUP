import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import QtCore
import MeetUP
import "../components"

Page {
    id: root
    property bool exitMode: false
    property bool validatorOnly: false
    property bool resultVisible: false
    property var scanResult: ({})
    onResultVisibleChanged: {
        if (!resultVisible) return
        if (scanResult.kind === "green") allowedSound.play()
        else if (scanResult.kind === "orange" || scanResult.kind === "red") errorSound.play()
    }
    readonly property bool activePage: validatorOnly ? app.validatorMode : root.StackView.status === StackView.Active
    readonly property bool hasEvent: app.validatorMode ? (app.publicEvent && app.publicEvent.code && app.publicEvent.code.length > 0) : (eventBox.currentValue && eventBox.currentValue !== "__code__")
    background: Rectangle { color: Theme.background }

    MediaDevices { id: mediaDevices }
    SoundEffect { id: allowedSound; source: "qrc:/qt/qml/MeetUP/assets/sounds/line_open.mp3" }
    SoundEffect { id: errorSound; source: "qrc:/qt/qml/MeetUP/assets/sounds/100-k-1-the-same-answer.mp3" }
    Settings {
        id: cameraSettings
        category: "Validator"
        property string lastCameraId: ""
    }

    function switchCamera() {
        const list = mediaDevices.videoInputs
        if (list.length < 2) return
        let idx = 0
        for (let i = 0; i < list.length; ++i) {
            if (list[i].id.toString() === camera.cameraDevice.id.toString()) {
                idx = i
                break
            }
        }
        const next = list[(idx + 1) % list.length]
        camera.cameraDevice = next
        cameraSettings.lastCameraId = next.id.toString()
    }

    function continueScanning() {
        resultVisible = false
        scanResult = ({})
        if (root.activePage)
            app.scanner.enabled = true
    }

    Component.onCompleted: {
        app.scanner.videoSink = videoOutput.videoSink
        app.scanner.enabled = true
        if (!app.cameraPermissionGranted) app.requestCameraPermission()
        if (!app.validatorMode && eventBox.currentValue && eventBox.currentValue !== "__code__") app.selectEvent(eventBox.currentValue)
    }
    Component.onDestruction: app.scanner.enabled = false
    StackView.onDeactivating: app.scanner.enabled = false
    StackView.onActivated: if (!resultVisible) app.scanner.enabled = true

    Connections {
        target: app.sheets
        function onRemoteValidationFinished(result) {
            if (!app.validatorMode || !root.activePage) return
            root.scanResult = result
            root.resultVisible = true
            app.scanner.enabled = false
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 14
            Layout.rightMargin: 14
            Layout.topMargin: 14
            IconButton {
                iconSource: "qrc:/qt/qml/MeetUP/assets/icons/back.svg"
                ToolTip.text: "Назад"
                onClicked: app.validatorMode ? app.exitValidatorMode() : app.stackView.pop()
            }
            Text { text: "Валидатор"; color: Theme.text; font.pixelSize: 24; font.weight: Font.Bold; Layout.fillWidth: true }
            AppButton {
                visible: mediaDevices.videoInputs.length > 1
                text: "Камера"
                primary: false
                implicitHeight: 42
                padding: 12
                font.pixelSize: 13
                onClicked: root.switchCamera()
            }
        }
        ComboBox {
            id: eventBox
            visible: !app.validatorMode
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            model: app.eventOptions
            textRole: "name"
            valueRole: "eventId"
            onCurrentValueChanged: if (!app.validatorMode && currentValue && currentValue !== "__code__") app.selectEvent(currentValue)
        }
        TextField {
            id: codeField
            visible: !app.validatorMode && eventBox.currentValue === "__code__"
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            placeholderText: "Введите код мероприятия"
            maximumLength: 8
            font.capitalization: Font.AllUppercase
            onAccepted: joinCodeButton.clicked()
        }
        AppButton {
            id: joinCodeButton
            visible: !app.validatorMode && eventBox.currentValue === "__code__"
            text: app.sheets.busy ? "Подключение…" : "Подключиться по коду"
            enabled: !app.sheets.busy && codeField.text.length === 8
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            onClicked: app.sheets.joinAsValidator(codeField.text)
        }
        Rectangle {
            visible: app.validatorMode
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            radius: 14
            color: Theme.surface
            border.color: Theme.border
            border.width: 1
            implicitHeight: pubCol.implicitHeight + 22
            ColumnLayout {
                id: pubCol
                anchors.fill: parent
                anchors.margins: 11
                spacing: 4
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Text {
                        text: app.publicEvent.name || "Мероприятие"
                        color: Theme.text
                        font.pixelSize: 18
                        font.weight: Font.DemiBold
                        wrapMode: Text.Wrap
                        Layout.fillWidth: true
                    }
                    Rectangle {
                        visible: app.validatorMode
                        width: 28
                        height: 28
                        radius: 14
                        color: Theme.success
                        Text {
                            anchors.centerIn: parent
                            text: "✓"
                            color: "#FFFFFF"
                            font.pixelSize: 19
                            font.weight: Font.Bold
                        }
                    }
                }
                Text {
                    text: "Данные загружены. Подключено по коду: " + (app.publicEvent.code || "")
                    color: Theme.success
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                Text {
                    text: (app.publicEvent.venue || "") + "  ·  " + (app.publicEvent.startAt || "")
                    color: Theme.textMuted
                    font.pixelSize: 13
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
            }
        }
        RowLayout {
            visible: !app.validatorMode
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            spacing: 8
            StatChip { title: "Вошло"; value: app.enteredCount; accent: Theme.success; Layout.fillWidth: true }
            StatChip { title: "Вышло"; value: app.exitedCount; accent: Theme.warning; Layout.fillWidth: true }
            StatChip { title: "Внутри"; value: app.insideCount; accent: Theme.primary; Layout.fillWidth: true }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            spacing: 10
            AppButton {
                text: "На вход"
                primary: !root.exitMode
                Layout.fillWidth: true
                onClicked: root.exitMode = false
            }
            AppButton {
                text: "На выход"
                primary: root.exitMode
                Layout.fillWidth: true
                onClicked: root.exitMode = true
            }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.bottomMargin: 16
            Layout.minimumHeight: 250
            radius: 20
            color: "#10141C"
            clip: true
            VideoOutput {
                id: videoOutput
                anchors.fill: parent
                fillMode: VideoOutput.PreserveAspectCrop
                visible: app.cameraPermissionGranted
            }
            Camera {
                id: camera
                active: app.cameraPermissionGranted && root.activePage && !root.resultVisible
                cameraDevice: {
                    const list = mediaDevices.videoInputs
                    for (let i = 0; i < list.length; ++i) {
                        if (list[i].id.toString() === cameraSettings.lastCameraId)
                            return list[i]
                    }
                    return mediaDevices.defaultVideoInput
                }
            }
            CaptureSession {
                id: captureSession
                videoOutput: videoOutput
                camera: camera
            }
            Rectangle {
                anchors.centerIn: parent
                width: Math.min(parent.width * 0.68, 250)
                height: width
                visible: app.cameraPermissionGranted
                color: "transparent"
                border.color: "#CCFFFFFF"
                border.width: 3
                radius: 18
            }
            ColumnLayout {
                anchors.centerIn: parent
                visible: !app.cameraPermissionGranted || !root.hasEvent
                width: parent.width - 40
                spacing: 12
                Text {
                    text: !root.hasEvent ? "Сначала создайте мероприятие" : "Для сканирования нужен доступ к камере"
                    color: "#FFFFFF"
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                AppButton {
                    visible: root.hasEvent
                    text: "Разрешить камеру"
                    onClicked: app.requestCameraPermission()
                }
            }
            Text {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 18
                visible: app.cameraPermissionGranted && root.hasEvent
                text: root.exitMode ? "Наведите камеру на QR — режим выхода" : "Наведите камеру на QR — режим входа"
                color: "#FFFFFF"
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 13
            }
        }
    }

    Connections {
        target: app.scanner
        function onCodeScanned(payload) {
            if (root.resultVisible || !root.activePage) return
            if (app.validatorMode) {
                app.scanner.enabled = false
                app.sheets.validateRemoteQr(app.publicEvent.code, payload, root.exitMode)
                return
            }
            const result = app.validatePayload(payload, root.exitMode)
            if (result.kind === "ignore") return
            root.scanResult = result
            root.resultVisible = true
            app.scanner.enabled = false
        }
    }

    Timer {
        interval: 1000
        running: root.resultVisible && root.scanResult.kind === "green"
        onTriggered: root.continueScanning()
    }

    Rectangle {
        anchors.fill: parent
        visible: root.resultVisible
        color: root.scanResult.color || Theme.danger
        z: 100
        ColumnLayout {
            anchors.centerIn: parent
            width: Math.min(parent.width - 48, 430)
            spacing: 17
            Rectangle {
                width: 82
                height: 82
                radius: 41
                color: "#26FFFFFF"
                Layout.alignment: Qt.AlignHCenter
                Text {
                    anchors.centerIn: parent
                    text: root.scanResult.kind === "green" ? "✓" : (root.scanResult.kind === "orange" ? "!" : "×")
                    color: "#FFFFFF"
                    font.pixelSize: 54
                    font.weight: Font.Medium
                }
            }
            Text {
                text: root.scanResult.title || ""
                color: "#FFFFFF"
                font.pixelSize: 31
                font.weight: Font.Bold
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Text {
                visible: !app.validatorMode && text.length > 0
                text: root.scanResult.guestName || ""
                color: "#FFFFFF"
                font.pixelSize: 22
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Text {
                text: root.scanResult.message || ""
                color: "#F2FFFFFF"
                font.pixelSize: 16
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            AppButton {
                visible: root.scanResult.kind !== "green"
                text: "Продолжить"
                primary: false
                Layout.fillWidth: true
                Layout.topMargin: 14
                onClicked: root.continueScanning()
            }
        }
    }
}
