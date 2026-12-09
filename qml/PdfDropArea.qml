import QtQuick
import org.kde.kirigami as Kirigami

DropArea {
    id: target
    signal pdfDropped(url file)
    function accepts(event) {
        return event.hasUrls && event.urls.length === 1
            && /^file:\/\/\/.*\.pdf$/i.test(event.urls[0].toString())
            && (event.supportedActions & Qt.CopyAction) !== 0
    }
    Rectangle {
        anchors.fill: parent
        visible: target.containsDrag
        color: "transparent"
        border.color: Kirigami.Theme.focusColor
        border.width: 2
    }
    onEntered: function(event) {
        if (accepts(event))
            event.accept(Qt.CopyAction)
        else
            event.accepted = false
    }
    onDropped: function(event) {
        if (accepts(event)) {
            event.accept(Qt.CopyAction)
            pdfDropped(event.urls[0])
        }
    }
}
