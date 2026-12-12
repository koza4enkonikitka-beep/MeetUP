import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtMultimedia
import MeetUP
import "../components"

Page {
    id: root
    property bool exitMode: false
    property bool resultVisible: false
    property var scanResult: ({})
    background: Rectangle { color: Theme.background }

    function continueScanning() {
        resultVisible = false
        scanResult = ({})
        if (root.StackView.status === StackView.Active)
            app.scanner.enabled = true
    }

    Component.onCompleted: {
        app.scanner.videoSink = videoOutput.videoSink
        app.scanner.enabled = true
        if (!app.cameraPermissionGranted) app.requestCameraPermission()
        if (eventBox.currentValue) app.selectEvent(eventBox.currentValue)
    }
    Component.onDestruction: app.scanner.enabled = false
    StackView.onDeactivating: app.scanner.enabled = false
    StackView.onActivated: if (!resultVisible) app.scanner.enabled = true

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
                onClicked: app.stackView.pop()
            }
            Text { text: "Валидатор"; color: Theme.text; font.pixelSize: 24; font.weight: Font.Bold; Layout.fillWidth: true }
        }
        ComboBox {
            id: eventBox
            Layout.fillWidth: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            model: app.eventModel
            textRole: "name"
            valueRole: "eventId"
            onCurrentValueChanged: if (currentValue) app.selectEvent(currentValue)
        }
        RowLayout {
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
                active: app.cameraPermissionGranted && root.StackView.status === StackView.Active && !root.resultVisible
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
                visible: !app.cameraPermissionGranted || eventBox.count === 0
                width: parent.width - 40
                spacing: 12
                Text {
                    text: eventBox.count === 0 ? "Сначала создайте мероприятие" : "Для сканирования нужен доступ к камере"
                    color: "#FFFFFF"
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                    Layout.fillWidth: true
                }
                AppButton {
                    visible: eventBox.count > 0
                    text: "Разрешить камеру"
                    onClicked: app.requestCameraPermission()
                }
            }
            Text {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 18
                visible: app.cameraPermissionGranted && eventBox.count > 0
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
            if (root.resultVisible || root.StackView.status !== StackView.Active) return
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
                visible: text.length > 0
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
