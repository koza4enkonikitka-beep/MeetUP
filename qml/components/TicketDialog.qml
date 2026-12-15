import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import MeetUP

Dialog {
    id: root
    property string guestId: ""
    property bool shareOnOpen: false
    property var guestData: ({})
    property var eventData: ({})
    readonly property var templateNames: ["Тёмный", "Яркий билет"].concat(app.customTemplates, ["QR справа"])
    modal: true
    standardButtons: Dialog.NoButton
    anchors.centerIn: parent
    width: Math.min(405, parent.width - 20)
    height: Math.min(780, parent.height - 24)
    padding: 14

    function showGuest(id, sendImmediately) {
        guestId = id
        guestData = app.guestById(id)
        if (!guestData.id)
            return
        eventData = app.eventById(guestData.eventId)
        shareOnOpen = sendImmediately
        open()
    }

    function exportAndShare() {
        ticketWrapper.grabToImage(function(result) {
            const path = app.ticketPath(root.guestId)
            if (result.saveToFile(path)) {
                if (app.shareTicket(path) && root.shareOnOpen)
                    root.close()
            } else {
                app.shareTicket("")
            }
        })
    }

    function selectTemplate(index) {
        const updated = Object.assign({}, eventData)
        updated.ticketTemplate = index === root.templateNames.length - 1 ? -1 : index
        eventData = updated
    }

    contentItem: ColumnLayout {
        spacing: 12
        Text {
            text: "Билет гостя"
            color: Theme.text
            font.pixelSize: 20
            font.weight: Font.DemiBold
            Layout.leftMargin: 5
        }
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: ticketWrapper.height * ticketWrapper.scale
            Rectangle {
                id: ticketWrapper
                width: ticket.width + 24
                height: ticket.height + 24
                color: "#FFFFFF"
                radius: 16
                anchors.horizontalCenter: parent.horizontalCenter
                scale: Math.min(1, parent.width / width)
                transformOrigin: Item.Top
                TicketCard {
                    id: ticket
                    anchors.centerIn: parent
                    eventData: root.eventData
                    guestData: root.guestData
                }
            }
        }
        AppButton {
            id: changeTemplateButton
            text: "Сменить шаблон"
            primary: false
            Layout.fillWidth: true
            onClicked: templateMenu.popup(changeTemplateButton, 0, -templateMenu.contentHeight)
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            AppButton { text: "Закрыть"; primary: false; Layout.fillWidth: true; onClicked: root.close() }
            AppButton {
                text: "Отправить"
                Layout.fillWidth: true
                onClicked: root.exportAndShare()
            }
        }
    }

    Menu {
        id: templateMenu
        Repeater {
            model: root.templateNames
            delegate: MenuItem {
                text: modelData
                checkable: true
                checked: root.eventData.ticketTemplate === index
                onTriggered: root.selectTemplate(index)
            }
        }
    }
}
