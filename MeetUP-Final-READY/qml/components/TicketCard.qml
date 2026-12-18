import QtQuick
import MeetUP

Rectangle {
    id: root
    property var eventData: ({})
    property var guestData: ({})

    readonly property int styleIndex: eventData.ticketTemplate !== undefined ? eventData.ticketTemplate : 0
    readonly property bool customStyle: styleIndex >= 2
    readonly property string customName: customStyle ? (app.customTemplates[styleIndex - 2] || "") : ""
    readonly property string customSource: customStyle && eventData.customTemplate !== undefined
        ? eventData.customTemplate : app.customTemplatePath(customName)
    readonly property bool rightQrLayout: styleIndex === -1 || (customStyle && app.customTemplateLayout(customName) === 1)

    width: rightQrLayout ? 540 : 340
    height: rightQrLayout ? 280 : 540
    radius: customStyle && customSource.length > 0 ? 0 : 18
    color: "#FFFFFF"
    border.color: customStyle && customSource.length > 0 ? "transparent" : "#E2E5EC"
    border.width: 1
    clip: true

    Image {
        visible: root.customSource.length > 0
        anchors.fill: parent
        source: root.customSource
        fillMode: Image.PreserveAspectCrop
    }

    Rectangle {
        width: root.rightQrLayout ? 168 : 220
        height: width
        radius: 14
        color: "#FFFFFF"
        border.color: "#E5E7EB"
        border.width: 1
        anchors.verticalCenter: parent.verticalCenter
        anchors.horizontalCenter: root.rightQrLayout ? undefined : parent.horizontalCenter
        anchors.right: root.rightQrLayout ? parent.right : undefined
        anchors.rightMargin: root.rightQrLayout ? 24 : 0

        QrCodeItem {
            anchors.fill: parent
            anchors.margins: 8
            text: root.guestData.qr || ""
            foreground: "#111827"
            background: "#FFFFFF"
        }
    }
}
