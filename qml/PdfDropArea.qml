import QtQuick
import org.kde.kirigami as Kirigami

DropArea {
    id: target
    signal pdfDropped(url file)
    property bool dragAccepted: false
    function accepts(event) {
        if (!event.hasUrls || event.urls.length !== 1)
            return false
        const raw = event.urls[0].toString().trim().split(/[?#]/, 1)[0]
        return /^file:(\/\/(localhost)?)?\/.*\.pdf$/i.test(raw)
    }
    function acceptDrop(event) {
        if (event.supportedActions & Qt.CopyAction)
            event.accept(Qt.CopyAction)
        else
            event.acceptProposedAction()
    }
    Rectangle {
        anchors.fill: parent
        visible: target.containsDrag && target.dragAccepted
        color: "transparent"
        border.color: Kirigami.Theme.focusColor
        border.width: 2
    }
    onEntered: function(event) {
        dragAccepted = accepts(event)
        if (dragAccepted)
            acceptDrop(event)
        else
            event.accepted = false
    }
    onExited: dragAccepted = false
    onDropped: function(event) {
        dragAccepted = false
        if (accepts(event)) {
            acceptDrop(event)
            pdfDropped(event.urls[0])
        } else {
            event.accepted = false
        }
    }
}
