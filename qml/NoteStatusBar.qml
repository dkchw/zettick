import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ToolBar {
    id: bar
    required property QtObject note
    property QtObject otherNote
    property string noteLabel: ""
    readonly property string stateText: bar.note.status.length || (bar.otherNote && bar.otherNote.status.length)
        ? qsTr("Needs attention") : bar.note.dirty || (bar.otherNote && bar.otherNote.dirty)
            ? qsTr("Unsaved") : qsTr("Saved")
    padding: 0
    implicitHeight: Math.max(Kirigami.Units.gridUnit * 1.5, labels.implicitHeight + Kirigami.Units.smallSpacing)

    contentItem: RowLayout {
        id: labels
        spacing: Kirigami.Units.largeSpacing
        Controls.Label {
            Layout.leftMargin: Kirigami.Units.largeSpacing
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: bar.noteLabel.length ? qsTr("%1 · %2").arg(bar.noteLabel, bar.stateText) : bar.stateText
        }
        Controls.ProgressBar {
            visible: bar.note.total > 0 && bar.width >= Kirigami.Units.gridUnit * 24
            Layout.preferredWidth: Kirigami.Units.gridUnit * 4
            from: 0
            to: Math.max(1, bar.note.total)
            value: bar.note.completed
            Accessible.name: qsTr("Checklist progress")
        }
        Controls.Label {
            visible: bar.note.total > 0
            Layout.rightMargin: Kirigami.Units.largeSpacing
            text: qsTr("%1 of %2 done").arg(bar.note.completed).arg(bar.note.total)
            Accessible.name: qsTr("%1 of %2 tasks completed").arg(bar.note.completed).arg(bar.note.total)
        }
    }
}
