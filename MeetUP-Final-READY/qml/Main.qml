import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import MeetUP
import "pages"

ApplicationWindow {
    id: window
    visible: true
    width: 410
    height: 840
    minimumWidth: 340
    minimumHeight: 620
    title: "MeetUP"
    color: Theme.background
    Material.theme: Theme.darkMode ? Material.Dark : Material.Light
    Material.accent: Theme.primary
    Material.background: Theme.surface
    Material.foreground: Theme.text

    Loader {
        anchors.fill: parent
        sourceComponent: app.unlocked ? shellComponent : (app.validatorMode ? validatorOnlyComponent : lockComponent)
    }
    Component.onCompleted: app.tryAutoUnlock()
    Component { id: lockComponent; LockPage {} }
    Component { id: validatorOnlyComponent; ValidatorPage { validatorOnly: true } }
    Component {
        id: shellComponent
        StackView {
            id: stackView
            initialItem: EventsPage {}
            Component.onCompleted: app.stackView = stackView
        }
    }

    Connections {
        target: app
        function onNotification(message) {
            if (!message || message.length === 0) return
            toastText.text = message
            toast.visible = true
            toastTimer.restart()
        }
    }
    Rectangle {
        id: toast
        visible: false
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 28
        width: Math.min(parent.width - 40, toastText.implicitWidth + 36)
        implicitHeight: toastText.implicitHeight + 24
        radius: 14
        color: "#E6252D3A"
        Text {
            id: toastText
            anchors.centerIn: parent
            width: Math.min(window.width - 76, implicitWidth)
            color: "#FFFFFF"
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            font.pixelSize: 13
        }
        Timer { id: toastTimer; interval: 3500; onTriggered: toast.visible = false }
        MouseArea { anchors.fill: parent; onClicked: toast.visible = false }
    }
}

