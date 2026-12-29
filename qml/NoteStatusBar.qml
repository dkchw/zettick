import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ToolBar {
    id: bar
    required property QtObject note
    readonly property string stateText: bar.note.status.length
        ? qsTr("Needs attention") : bar.note.dirty
            ? qsTr("Unsaved") : qsTr("Saved")
    padding: 0
    implicitHeight: Math.max(Kirigami.Units.gridUnit * 1.5, labels.implicitHeight + Kirigami.Units.smallSpacing)

    contentItem: RowLayout {
        id: labels
        spacing: Kirigami.Units.largeSpacing
        Controls.Label {
            Layout.leftMargin: Kirigami.Units.largeSpacing
            Layout.rightMargin: Kirigami.Units.largeSpacing
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: bar.note.fileName && bar.note.fileName.length
                ? qsTr("%1 · %2").arg(bar.note.fileName, bar.stateText) : bar.stateText
        }
    }
}
