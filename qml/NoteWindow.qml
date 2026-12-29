import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ApplicationWindow {
    id: root

    required property QtObject note
    property QtObject repository
    property QtObject settings
    property QtObject pdfTools
    property QtObject lifecycle
    readonly property QtObject activeNote: repository && repository.activeNote ? repository.activeNote : note
    property int mode: 0
    property bool pdfActive: false
    property int pdfTab: 1
    readonly property bool empty: !activeNote.source.trim().length
    readonly property real inset: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
    readonly property real noteFontSize: settings && settings.noteSize > 0
        ? settings.noteSize : settings && settings.systemFontSize ? settings.systemFontSize : font.pointSize
    readonly property real monoFontSize: settings && settings.monoSize > 0
        ? settings.monoSize : noteFontSize
    readonly property bool wrapText: settings ? settings.wrapText : true
    property Item selectionPane
    readonly property string selectedText: selectionPane && selectionPane.visible ? selectionPane.selectedText : ""

    title: activeNote && activeNote.fileName ? qsTr("%1 — Zettick").arg(activeNote.fileName) : qsTr("Zettick")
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
        if (!root.pdfActive && root.mode === 0 && index !== 0)
            liveEditor.deactivateBlock()
        root.pdfActive = false
        root.mode = index
        if (index === 2)
            markdownSource.focusEditor()
    }

    function selectPdfTab(tab) {
        if (!root.pdfTools)
            return
        if (!root.pdfActive && root.mode === 0)
            liveEditor.deactivateBlock()
        root.pdfTab = tab
        root.pdfActive = true
    }

    function openSettings() { preferences.openSettings() }
    function openHistory() { historyDialog.openHistory() }

    header: NoteToolbar {
        id: toolbar
        mode: root.mode
        pdfActive: root.pdfActive
        pdfTab: root.pdfTab
        canCopy: !root.empty
        hasSelection: !!root.selectedText.length
        onSelectMode: index => root.selectMode(index)
        onSelectPdfTab: tab => root.selectPdfTab(tab)
        onPdfDropped: function(url) {
            if (!root.pdfTools || root.pdfTools.busy)
                return
            root.selectPdfTab(1)
            root.pdfTools.load(url)
        }
        onOpenHistory: root.openHistory()
        hasPdfTools: !!root.pdfTools
        onOpenAbout: aboutDialog.openAbout()
        onOpenSettings: root.openSettings()
        onCopySource: root.activeNote.copySource()
        onCopySelection: root.activeNote.copySelection(root.selectedText)
    }

    PdfDropArea {
        anchors.fill: parent
        z: 3
        enabled: !!root.pdfTools && !root.pdfTools.busy
        onPdfDropped: function(url) {
            root.pdfActive = true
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
        repository: root.repository
        activeNote: root.activeNote
        onNoteSwitched: {
            liveEditor.deactivateBlock()
            root.pdfActive = false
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
        return repository ? repository.flush() : note.flush()
    }

    function draftsPreserved() {
        return repository ? (!repository.dirty || repository.hasRecoveryDraft)
            : (!note.dirty || note.hasRecoveryDraft)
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
        currentIndex: root.pdfActive ? 3 : root.mode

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
                text: qsTr("No note yet")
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

        PdfPane {
            id: pdfPane
            tools: root.pdfTools
            currentTab: root.pdfTab
        }
    }

    ConflictBanner {
        id: banner
        height: visible ? implicitHeight : 0
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        note: root.activeNote
        legacyDraft: root.lifecycle ? root.lifecycle.legacyDraft : ""
        visible: !root.pdfActive && (banner.affected !== null || legacyDraft.length > 0)
        z: 2
    }

    footer: NoteStatusBar {
        id: status
        note: root.activeNote
    }
}
