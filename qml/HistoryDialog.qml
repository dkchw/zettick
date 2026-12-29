import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ApplicationWindow {
    id: dialog
    objectName: "historyDialog"
    required property Window ownerWindow
    required property QtObject activeNote
    property QtObject repository
    signal noteSwitched()

    property string selectedId: ""
    property string selectedContent: ""
    property bool selectedMatchesCurrent: false
    property string targetNoteName: ""
    readonly property var noteEntries: repository && repository.notes ? repository.notes : []
    readonly property bool activeNoteSavedOnDisk: !!repository
        && noteEntries.some(item => item.name === repository.activeName)
    readonly property var entries: activeNote && activeNote.history ? activeNote.history : []

    title: qsTr("Notes & history")
    transientParent: ownerWindow
    flags: Qt.Dialog
    modality: Qt.WindowModal
    visible: false
    font: ownerWindow.font
    palette: ownerWindow.palette
    color: palette.window
    minimumWidth: Math.min(screen.desktopAvailableWidth, Kirigami.Units.gridUnit * 16)
    minimumHeight: Math.min(screen.desktopAvailableHeight, Kirigami.Units.gridUnit * 14)
    width: Math.min(screen.desktopAvailableWidth, Math.max(460, Kirigami.Units.gridUnit * 30))
    height: Math.min(screen.desktopAvailableHeight, Math.max(520, Kirigami.Units.gridUnit * 32))

    Connections {
        target: dialog.ownerWindow
        function onVisibleChanged() { if (!dialog.ownerWindow.visible) dialog.hide() }
    }
    Connections {
        target: dialog.activeNote
        function onHistoryChanged() { dialog.syncSelection() }
    }
    onActiveNoteChanged: {
        dialog.selectedId = ""
        dialog.syncSelection()
    }
    Shortcut { sequence: "Escape"; onActivated: dialog.close() }

    function syncSelection() {
        const list = dialog.entries
        if (!list.length || !dialog.activeNote) {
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
        if (dialog.repository)
            dialog.repository.refresh()
        dialog.selectedId = ""
        dialog.syncSelection()
        show()
        requestActivate()
    }

    function openRename(name) {
        dialog.targetNoteName = name
        const stem = name.replace(/\.md$/i, "")
        renameField.text = stem
        renameError.text = ""
        renameDialog.open()
        Qt.callLater(() => {
            renameField.forceActiveFocus()
            renameField.selectAll()
        })
    }

    function openDelete(name) {
        dialog.targetNoteName = name
        deleteDialog.open()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing * 2
        spacing: Kirigami.Units.smallSpacing

        Flow {
            visible: !!dialog.repository
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing
            Controls.Button {
                objectName: "newNoteButton"
                text: qsTr("New note")
                icon.name: "document-new"
                onClicked: {
                    const created = dialog.repository.createNote()
                    if (created.length) {
                        feedback.text = qsTr("Created %1.").arg(created)
                        dialog.noteSwitched()
                    } else {
                        feedback.text = dialog.repository.message
                    }
                }
            }
            Controls.Button {
                objectName: "renameNoteButton"
                text: qsTr("Rename")
                icon.name: "edit-rename"
                enabled: dialog.activeNoteSavedOnDisk
                onClicked: dialog.openRename(dialog.repository.activeName)
            }
            Controls.Button {
                objectName: "deleteNoteButton"
                text: qsTr("Delete")
                icon.name: "edit-delete"
                enabled: dialog.activeNoteSavedOnDisk
                onClicked: dialog.openDelete(dialog.repository.activeName)
            }
            Controls.Button {
                objectName: "openNotesFolderButton"
                text: qsTr("Open folder")
                icon.name: "folder-open"
                onClicked: dialog.repository.openNotesFolder()
            }
        }

        Controls.Label {
            visible: !!dialog.repository
            Layout.topMargin: Kirigami.Units.smallSpacing
            text: qsTr("Saved notes")
            font.weight: Font.DemiBold
        }

        Controls.Label {
            visible: !!dialog.repository && dialog.noteEntries.length === 0
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("No saved notes yet. Start typing or click New note.")
        }

        Controls.ScrollView {
            visible: !!dialog.repository && dialog.noteEntries.length > 0
            Layout.fillWidth: true
            Layout.preferredHeight: Math.min(Kirigami.Units.gridUnit * 7, Math.max(0, notesList.contentHeight))
            clip: true
            ListView {
                id: notesList
                objectName: "notesList"
                model: dialog.noteEntries
                delegate: Controls.ItemDelegate {
                    id: noteDelegate
                    required property var modelData
                    width: ListView.view.width
                    highlighted: !!dialog.repository && dialog.repository.activeName === modelData.name
                    text: modelData.name
                    onClicked: {
                        if (dialog.repository.openNote(noteDelegate.modelData.name)) {
                            feedback.text = ""
                            dialog.noteSwitched()
                        } else {
                            feedback.text = dialog.repository.message
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Kirigami.Units.smallSpacing
            spacing: Kirigami.Units.smallSpacing
            Controls.Label {
                Layout.fillWidth: true
                text: dialog.activeNote
                    ? qsTr("History — %1").arg(dialog.activeNote.fileName) : qsTr("History")
                font.weight: Font.DemiBold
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
            Layout.preferredHeight: Math.min(Kirigami.Units.gridUnit * 7, Math.max(0, historyList.contentHeight))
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
                        dialog.selectedId = entryDelegate.modelData.id
                        dialog.selectedMatchesCurrent = !!entryDelegate.modelData.matchesCurrent
                        dialog.selectedContent = dialog.activeNote.historyContent(entryDelegate.modelData.id)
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

    Controls.Dialog {
        id: renameDialog
        objectName: "renameDialog"
        parent: Controls.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 16, Kirigami.Units.gridUnit * 22)
        title: qsTr("Rename note")
        modal: true
        standardButtons: Controls.Dialog.Ok | Controls.Dialog.Cancel
        onAccepted: {
            const renamed = dialog.repository.renameNote(dialog.targetNoteName, renameField.text)
            if (renamed.length) {
                feedback.text = qsTr("Renamed to %1.").arg(renamed)
                dialog.noteSwitched()
            } else {
                renameError.text = dialog.repository.message
                Qt.callLater(() => renameDialog.open())
            }
        }
        contentItem: ColumnLayout {
            Controls.TextField {
                id: renameField
                objectName: "renameField"
                Layout.fillWidth: true
                placeholderText: qsTr("Note name")
                Accessible.name: qsTr("New note name")
                onAccepted: renameDialog.accept()
            }
            Controls.Label {
                id: renameError
                visible: text.length > 0
                Layout.fillWidth: true
                wrapMode: Text.Wrap
            }
        }
    }

    Controls.Dialog {
        id: deleteDialog
        objectName: "deleteDialog"
        parent: Controls.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 16, Kirigami.Units.gridUnit * 22)
        title: qsTr("Delete note?")
        modal: true
        standardButtons: Controls.Dialog.Yes | Controls.Dialog.Cancel
        onAccepted: {
            const ok = dialog.repository.deleteNote(dialog.targetNoteName)
            feedback.text = ok
                ? qsTr("Deleted %1.").arg(dialog.targetNoteName)
                : dialog.repository.message
            if (ok)
                dialog.noteSwitched()
        }
        contentItem: Controls.Label {
            wrapMode: Text.WordWrap
            text: qsTr("Delete \"%1\" permanently? This cannot be undone.").arg(dialog.targetNoteName)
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
