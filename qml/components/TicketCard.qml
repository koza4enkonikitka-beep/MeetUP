import QtQuick
import QtQuick.Layouts
import MeetUP

Rectangle {
    id: root
    property var eventData: ({})
    property var guestData: ({})
    readonly property int styleIndex: eventData.ticketTemplate !== undefined ? eventData.ticketTemplate : 0
    readonly property bool rightQrStyle: styleIndex === -1
    readonly property bool customStyle: styleIndex >= 2
    readonly property string customName: customStyle ? (app.customTemplates[styleIndex - 2] || "") : ""
    readonly property string customSource: customStyle && eventData.customTemplate !== undefined
        ? eventData.customTemplate : app.customTemplatePath(customName)
    readonly property bool splitLayout: rightQrStyle || (customStyle && app.customTemplateLayout(customName) === 1)
    // 0 — тёмный, 1 — яркий, -1 — QR справа, 2+ — пользовательские шаблоны
    readonly property bool darkStyle: !customStyle && !rightQrStyle && styleIndex === 0
    readonly property bool vividStyle: !customStyle && !rightQrStyle && styleIndex === 1
    readonly property color cardColor: customStyle ? "#FFFFFF" : (darkStyle ? "#12233F" : "#FFFFFF")
    readonly property color ink: darkStyle ? "#FFFFFF" : "#111827"
    readonly property color accent: darkStyle ? "#D8B45A" : "#4F46E5"
    readonly property int cornerRadius: customStyle ? 0 : (vividStyle ? 18 : 24)
    width: splitLayout ? 540 : 340
    height: splitLayout ? 280 : 540
    radius: cornerRadius
    color: cardColor
    border.color: styleIndex === 0 ? "#E2E5EC" : "transparent"
    border.width: 1
    clip: true

    Image {
        visible: root.customStyle
        anchors.fill: parent
        source: root.customSource
        fillMode: Image.PreserveAspectCrop
    }
    Rectangle {
        visible: root.customStyle
        anchors.fill: parent
        color: "#59FFFFFF"
    }

    // Градиентный фон яркого билета
    Rectangle {
        visible: root.vividStyle
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#7C3AED" }
            GradientStop { position: 0.55; color: "#5B3DF5" }
            GradientStop { position: 1.0; color: "#2563EB" }
        }
    }
    // Боковые вырезы-нотчи (перфорация) яркого билета
    Rectangle {
        visible: root.vividStyle
        width: 34; height: 34; radius: 17
        color: "#F4F5FA"
        anchors.verticalCenter: parent.verticalCenter
        anchors.left: parent.left
        anchors.leftMargin: -17
    }
    Rectangle {
        visible: root.vividStyle
        width: 34; height: 34; radius: 17
        color: "#F4F5FA"
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: -17
    }
    // Пунктирная линия отрыва
    Rectangle {
        visible: root.vividStyle
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        height: 2
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "#00FFFFFF" }
            GradientStop { position: 0.06; color: "#8FFFFFFF" }
            GradientStop { position: 0.94; color: "#8FFFFFFF" }
            GradientStop { position: 1.0; color: "#00FFFFFF" }
        }
    }

    Rectangle {
        visible: !root.customStyle && !root.vividStyle && !root.darkStyle
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 12
        radius: root.cornerRadius
        color: root.accent
    }

    RowLayout {
        visible: root.splitLayout
        anchors.fill: parent
        anchors.margins: 22
        spacing: 16
        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: 10
            Text {
                text: "MEETUP / EVENT PASS"
                color: root.accent
                font.pixelSize: 10
                font.weight: Font.Bold
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Text {
                text: root.eventData.name || "Мероприятие"
                color: root.ink
                font.pixelSize: 20
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Text {
                text: (root.eventData.venue || "") + "\n" + (root.eventData.startAt || "")
                color: "#667085"
                font.pixelSize: 12
                lineHeight: 1.25
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Text {
                text: root.guestData.fullName || "ФИО гостя"
                color: root.ink
                font.pixelSize: 16
                font.weight: Font.DemiBold
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                Layout.fillWidth: true
                Layout.topMargin: 12
            }
        }
        Rectangle {
            Layout.preferredWidth: 150
            Layout.preferredHeight: 150
            Layout.alignment: Qt.AlignVCenter
            radius: 12
            color: "#FFFFFF"
            border.color: "#E5E7EB"
            border.width: 1
            QrCodeItem {
                anchors.fill: parent
                anchors.margins: 8
                text: root.guestData.qr || ""
                foreground: "#111827"
                background: "#FFFFFF"
            }
        }
    }

    ColumnLayout {
        visible: !root.splitLayout
        anchors.fill: parent
        anchors.margins: 25
        anchors.leftMargin: root.vividStyle ? 25 : (root.darkStyle ? 25 : 34)
        anchors.bottomMargin: root.vividStyle ? 20 : 25
        spacing: 11
        Text {
            text: "MEETUP  /  EVENT PASS"
            color: root.vividStyle ? "#E9D5FF" : (root.darkStyle ? root.accent : root.accent)
            font.pixelSize: 12
            font.weight: Font.Bold
            font.letterSpacing: 1.6
            Layout.fillWidth: true
        }
        Text {
            text: root.eventData.name || "Мероприятие"
            color: root.ink
            font.pixelSize: 25
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            Layout.fillWidth: true
            Layout.topMargin: 3
        }
        Text {
            text: (root.eventData.venue || "") + "\n" + (root.eventData.startAt || "")
            color: root.vividStyle ? "#DDD6FE" : (root.darkStyle ? "#D4DCE8" : "#667085")
            font.pixelSize: 13
            lineHeight: 1.25
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: 4
            width: 218
            height: 218
            radius: root.vividStyle ? 16 : 14
            color: "#FFFFFF"
            border.color: "#E5E7EB"
            border.width: 1
            QrCodeItem {
                anchors.fill: parent
                anchors.margins: 8
                text: root.guestData.qr || ""
                foreground: "#111827"
                background: "#FFFFFF"
            }
        }
        Text {
            text: root.guestData.fullName || "ФИО гостя"
            color: root.ink
            font.pixelSize: 20
            font.weight: Font.DemiBold
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            maximumLineCount: 2
            elide: Text.ElideRight
            Layout.fillWidth: true
            Layout.topMargin: 2
        }
        // Нижний блок яркого билета в стиле настоящего билета
        RowLayout {
            visible: root.vividStyle
            Layout.fillWidth: true
            Layout.topMargin: 2
            spacing: 14
            ColumnLayout {
                spacing: 2
                Text { text: "NAME"; color: "#E9D5FF"; font.pixelSize: 10; font.weight: Font.Bold; font.letterSpacing: 1 }
                Text { text: root.guestData.fullName || "Гость"; color: "#FFFFFF"; font.pixelSize: 13; font.weight: Font.Medium; elide: Text.ElideRight; Layout.maximumWidth: 150 }
            }
            Rectangle { Layout.fillWidth: true }
        }
    }
}
