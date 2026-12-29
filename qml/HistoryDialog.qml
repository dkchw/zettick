import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ApplicationWindow {
    id: dialog
    objectName: "historyDialog"
    required property Window ownerWindow
    required property QtObject primaryNote
    property QtObject secondaryNote
    required property QtObject activeNote
    signal switchNote(QtObject target)

    property string selectedId: ""
    property string selectedContent: ""
    property bool selectedMatchesCurrent: false
    readonly property var entries: activeNote && activeNote.history ? activeNote.history : []

    title: qsTr("Note history")
    transientParent: ownerWindow
    flags: Qt.Dialog
    modality: Qt.WindowModal
    visible: false
    font: ownerWindow.font
    palette: ownerWindow.palette
    color: palette.window
    minimumWidth: Math.min(screen.desktopAvailableWidth, Kirigami.Units.gridUnit * 16)
    minimumHeight: Math.min(screen.desktopAvailableHeight, Kirigami.Units.gridUnit * 14)
    width: Math.min(screen.desktopAvailableWidth, Math.max(420, Kirigami.Units.gridUnit * 28))
    height: Math.min(screen.desktopAvailableHeight, Math.max(440, Kirigami.Units.gridUnit * 26))

    Connections {
        target: dialog.ownerWindow
        function onVisibleChanged() { if (!dialog.ownerWindow.visible) dialog.hide() }
    }
    Connections {
        target: dialog.activeNote
        function onHistoryChanged() { dialog.syncSelection() }
    }
    Shortcut { sequence: "Escape"; onActivated: dialog.close() }

    function syncSelection() {
        const list = dialog.entries
        if (!list.length) {
            dialog.selectedId = ""
            dialog.selectedContent = ""
            dialog.selectedMatchesCurrent = false
            return
        }
        let match = list.find(item => item.id === dialog.selectedId)
        if (!match)
            match = list[0]
        dialog.selectedId = match.id
        dialog.selectedMatchesCurrent = !!match.matchesCurrent
        dialog.selectedContent = dialog.activeNote.historyContent(match.id)
    }

    function openHistory() {
        feedback.text = ""
        if (dialog.secondaryNote)
            noteSwitcher.currentIndex = dialog.activeNote === dialog.secondaryNote ? 1 : 0
        dialog.selectedId = ""
        dialog.syncSelection()
        show()
        requestActivate()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing * 2
        spacing: Kirigami.Units.largeSpacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing
            Controls.ComboBox {
                id: noteSwitcher
                objectName: "noteSwitcher"
                visible: !!dialog.secondaryNote
                Layout.fillWidth: true
                Accessible.name: qsTr("Active note")
                model: dialog.secondaryNote ? [
                    qsTr("Checklist (%1)").arg(dialog.primaryNote.fileName),
                    qsTr("Companion notes (%1)").arg(dialog.secondaryNote.fileName)
                ] : []
                onActivated: function(index) {
                    const next = index === 1 ? dialog.secondaryNote : dialog.primaryNote
                    if (next !== dialog.activeNote) {
                        feedback.text = ""
                        dialog.selectedId = ""
                        dialog.switchNote(next)
                        Qt.callLater(dialog.syncSelection)
                    }
                }
            }
            Controls.Label {
                visible: !dialog.secondaryNote
                Layout.fillWidth: true
                text: dialog.activeNote ? dialog.activeNote.fileName : ""
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
            }
            Controls.Button {
                objectName: "saveSnapshotButton"
                text: qsTr("Save snapshot")
                icon.name: "document-save"
                enabled: !!dialog.activeNote && !dialog.activeNote.readOnly
                onClicked: {
                    const ok = dialog.activeNote.saveSnapshot()
                    feedback.text = ok ? qsTr("Snapshot saved.") : qsTr("Could not save a snapshot.")
                    if (ok)
                        dialog.selectedId = ""
                    dialog.syncSelection()
                }
            }
        }

        Controls.Label {
            visible: dialog.entries.length === 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("No snapshots saved yet. Snapshots are created automatically when saving changes, or use Save snapshot above.")
        }

        Controls.ScrollView {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(Kirigami.Units.gridUnit * 8, Math.max(0, historyList.contentHeight))
            visible: dialog.entries.length > 0
            clip: true
            ListView {
                id: historyList
                objectName: "historyList"
                model: dialog.entries
                delegate: Controls.ItemDelegate {
                    id: entryDelegate
                    required property var modelData
                    width: ListView.view.width
                    highlighted: dialog.selectedId === modelData.id
                    text: modelData.matchesCurrent
                        ? qsTr("%1  ·  Current").arg(modelData.label) : modelData.label
                    contentItem: ColumnLayout {
                        spacing: 0
                        Controls.Label {
                            Layout.fillWidth: true
                            text: entryDelegate.modelData.matchesCurrent
                                ? qsTr("%1  ·  Current").arg(entryDelegate.modelData.label)
                                : entryDelegate.modelData.label
                            font.weight: entryDelegate.highlighted ? Font.DemiBold : Font.Normal
                            elide: Text.ElideRight
                        }
                        Controls.Label {
                            Layout.fillWidth: true
                            text: entryDelegate.modelData.summary
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            opacity: 0.75
                        }
                    }
                    onClicked: {
                        dialog.selectedId = modelData.id
                        dialog.selectedMatchesCurrent = !!modelData.matchesCurrent
                        dialog.selectedContent = dialog.activeNote.historyContent(modelData.id)
                        feedback.text = ""
                    }
                }
            }
        }

        Controls.Label {
            visible: dialog.selectedId.length > 0
            text: qsTr("Snapshot preview")
        }

        Controls.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: dialog.selectedId.length > 0
            contentWidth: availableWidth
            Controls.TextArea {
                objectName: "historyPreview"
                text: dialog.selectedContent
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                textFormat: TextEdit.PlainText
                font.family: "monospace"
                Accessible.name: qsTr("Snapshot preview")
            }
        }

        Controls.Label {
            id: feedback
            visible: text.length > 0
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }

        Item {
            Layout.fillHeight: true
            visible: dialog.selectedId.length === 0
        }
    }

    footer: Controls.DialogButtonBox {
        standardButtons: Controls.DialogButtonBox.Close
        onRejected: dialog.close()
        Controls.Button {
            objectName: "restoreSnapshotButton"
            text: qsTr("Restore")
            icon.name: "edit-undo"
            Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.ActionRole
            enabled: dialog.selectedId.length > 0 && !!dialog.activeNote
                && !dialog.activeNote.readOnly && !dialog.activeNote.conflict
                && !dialog.selectedMatchesCurrent
            onClicked: {
                const ok = dialog.activeNote.restoreSnapshot(dialog.selectedId)
                feedback.text = ok
                    ? qsTr("Snapshot restored. Previous content was saved to history.")
                    : qsTr("Could not restore this snapshot.")
                dialog.syncSelection()
            }
        }
    }
}
