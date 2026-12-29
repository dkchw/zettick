import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ApplicationWindow {
    id: root

    required property QtObject note
    property QtObject additional
    property QtObject settings
    property QtObject pdfTools
    property QtObject lifecycle
    property QtObject activeNote: note
    property int mode: 0
    readonly property bool empty: !activeNote.source.trim().length
    readonly property real inset: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
    readonly property real noteFontSize: settings && settings.noteSize > 0
        ? settings.noteSize : settings && settings.systemFontSize ? settings.systemFontSize : font.pointSize
    readonly property real monoFontSize: settings && settings.monoSize > 0
        ? settings.monoSize : noteFontSize
    readonly property bool wrapText: settings ? settings.wrapText : true
    property Item selectionPane
    readonly property string selectedText: selectionPane && selectionPane.visible ? selectionPane.selectedText : ""

    title: activeNote === additional && additional ? qsTr("Zettick — Companion notes") : qsTr("Zettick")
    color: palette.base
    visible: !lifecycle
    width: 360
    height: 600
    minimumWidth: Math.max(240, Kirigami.Units.gridUnit * 12)
    minimumHeight: Math.max(180, toolbar.implicitHeight + status.implicitHeight + Kirigami.Units.gridUnit * 5)
    Binding {
        target: root
        property: "font.pointSize"
        when: root.settings && root.settings.interfaceSize > 0
        value: root.settings ? root.settings.interfaceSize : 0
        restoreMode: Binding.RestoreBindingOrValue
    }

    onClosing: function(event) {
        if (lifecycle) {
            event.accepted = false
            lifecycle.requestClose()
        }
    }

    function selectMode(index) {
        if (root.mode === 0 && index !== 0)
            liveEditor.deactivateBlock()
        root.mode = index
        if (index === 2)
            markdownSource.focusEditor()
    }

    function openSettings() { preferences.openSettings() }
    function openHistory() { historyDialog.openHistory() }

    header: NoteToolbar {
        id: toolbar
        mode: root.mode
        canCopy: !root.empty
        hasUnfinished: root.activeNote.completed < root.activeNote.total
        hasSelection: !!root.selectedText.length
        onSelectMode: index => root.selectMode(index)
        onOpenHistory: root.openHistory()
        hasPdfTools: !!root.pdfTools
        onOpenPdfTools: pdfWindow.present(1)
        onOpenAbout: aboutDialog.openAbout()
        onOpenSettings: root.openSettings()
        onCopySource: root.activeNote.copySource()
        onCopySelection: root.activeNote.copySelection(root.selectedText)
        onCopyUnfinished: root.activeNote.copyUnfinished()
    }

    PdfWindow {
        id: pdfWindow
        objectName: "pdfWindow"
        tools: root.pdfTools
        transientParent: root
        font: root.font
    }
    onVisibleChanged: if (!visible && pdfWindow.visible) pdfWindow.hide()

    PdfDropArea {
        anchors.fill: parent
        z: 3
        enabled: !!root.pdfTools && !root.pdfTools.busy
        onPdfDropped: function(url) {
            pdfWindow.present()
            root.pdfTools.load(url)
        }
    }

    SettingsDialog {
        id: preferences
        ownerWindow: root
        settings: root.settings
    }

    HistoryDialog {
        id: historyDialog
        ownerWindow: root
        primaryNote: root.note
        secondaryNote: root.additional
        activeNote: root.activeNote
        onSwitchNote: function(target) {
            liveEditor.deactivateBlock()
            root.activeNote = target
        }
    }

    AboutDialog {
        id: aboutDialog
        ownerWindow: root
    }

    Shortcut {
        sequence: "Ctrl+E"
        onActivated: root.selectMode(root.mode === 2 ? 0 : 2)
    }

    Shortcut { sequences: [StandardKey.Save]; onActivated: root.flushDocuments() }
    Shortcut { sequences: [StandardKey.Close]; onActivated: root.close() }

    function flushDocuments() {
        const saved = note.flush()
        const companionSaved = !additional || additional.flush()
        return saved && companionSaved
    }

    function draftsPreserved() {
        return (!note.dirty || note.hasRecoveryDraft)
            && (!additional || !additional.dirty || additional.hasRecoveryDraft)
    }

    function confirmQuit() { quitDraft.open() }

    Controls.Dialog {
        id: quitDraft
        title: qsTr("Quit with a recovery draft?")
        modal: true
        anchors.centerIn: parent
        width: Math.min(root.width - root.inset * 2, Kirigami.Units.gridUnit * 23)
        standardButtons: Controls.Dialog.Yes | Controls.Dialog.Cancel
        onAccepted: root.lifecycle.quitWithDrafts()
        height: Math.min(root.height - root.inset * 2, draftMessage.contentHeight + 95)
        contentItem: Controls.Label {
            id: draftMessage
            text: qsTr("Your unsaved edits will be kept as recovery drafts.")
            wrapMode: Text.WordWrap
        }
    }

    function confirmClose() { closeChoice.open() }

    Controls.Dialog {
        id: closeChoice
        title: qsTr("Quit Zettick?")
        modal: true
        anchors.centerIn: parent
        standardButtons: Controls.Dialog.Yes | Controls.Dialog.Cancel
        onAccepted: root.lifecycle.quit()
        footer: Controls.DialogButtonBox {
            standardButtons: Controls.DialogButtonBox.Yes | Controls.DialogButtonBox.Cancel
            Controls.Button {
                text: qsTr("Hide to tray")
                Controls.DialogButtonBox.buttonRole: Controls.DialogButtonBox.ActionRole
                onClicked: {
                    closeChoice.close()
                    root.lifecycle.hideToTray()
                }
            }
        }
    }

    StackLayout {
        anchors.top: banner.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        currentIndex: root.mode

        MarkdownLiveEditor {
            id: liveEditor
            note: root.activeNote
            documentSize: root.noteFontSize
            monoSize: root.monoFontSize
            wrapText: root.wrapText
            inset: root.inset
            onSelectedTextChanged: if (selectedText.length) root.selectionPane = liveEditor
        }

        Item {
            MarkdownPreview {
                id: preview
                anchors.fill: parent
                onSelectedTextChanged: if (selectedText.length) root.selectionPane = preview
                visible: !root.empty
                note: root.activeNote
                documentSize: root.noteFontSize
                inset: root.inset
            }

            Kirigami.PlaceholderMessage {
                objectName: "emptyNotePrompt"
                anchors.centerIn: parent
                width: parent.width - root.inset * 2
                visible: root.empty
                text: qsTr("No checklist yet")
                helpfulAction: Kirigami.Action {
                    icon.name: "document-edit"
                    text: qsTr("Write a note")
                    onTriggered: root.selectMode(2)
                }
            }
        }

        MarkdownSourceEditor {
            id: markdownSource
            onSelectedTextChanged: if (selectedText.length) root.selectionPane = markdownSource
            note: root.activeNote
            editorName: "markdownEditor"
            prompt: qsTr("Markdown source")
            wrapText: root.wrapText
            documentSize: root.monoFontSize
            inset: root.inset
        }
    }

    ConflictBanner {
        id: banner
        height: visible ? implicitHeight : 0
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        note: root.note
        additional: root.additional
        legacyDraft: root.lifecycle ? root.lifecycle.legacyDraft : ""
        z: 2
    }

    footer: NoteStatusBar {
        id: status
        note: root.activeNote
        otherNote: root.activeNote === root.note ? root.additional : root.note
        noteLabel: root.activeNote === root.additional && root.additional ? qsTr("Companion notes") : ""
    }
}
