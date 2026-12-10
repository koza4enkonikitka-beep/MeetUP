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
    modal: true
    standardButtons: Dialog.NoButton
    anchors.centerIn: parent
    width: Math.min(405, parent.width - 20)
    height: Math.min(690, parent.height - 24)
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
        ticket.grabToImage(function(result) {
            const path = app.ticketPath(root.guestId)
            if (result.saveToFile(path)) {
                if (app.shareTicket(path) && root.shareOnOpen)
                    root.close()
            } else {
                app.shareTicket("")
            }
        })
    }

    onOpened: if (shareOnOpen) Qt.callLater(exportAndShare)

    contentItem: ColumnLayout {
        spacing: 12
        Text {
            text: "Билет гостя"
            color: Theme.text
            font.pixelSize: 20
            font.weight: Font.DemiBold
            Layout.leftMargin: 5
        }
        TicketCard {
            id: ticket
            eventData: root.eventData
            guestData: root.guestData
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            Layout.preferredHeight: 540
            Layout.maximumWidth: 340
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
}
