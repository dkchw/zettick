import QtQuick
import QtQuick.Controls as Controls

Controls.ScrollView {
    id: pane
    required property QtObject note
    required property string editorName
    required property string prompt
    required property bool wrapText
    required property real documentSize
    required property real inset
    property alias selectedText: editor.selectedText

    function focusEditor() { editor.forceActiveFocus() }

    property real naturalWidth: 0
    function updateScrollWidth() {
        if (!wrapText)
            naturalWidth = Math.ceil(editor.contentWidth + editor.leftPadding + editor.rightPadding)
    }
    onWrapTextChanged: Qt.callLater(updateScrollWidth)
    onNoteChanged: {
        if (editor.initialized)
            editor.resetSource()
    }
    contentWidth: wrapText ? availableWidth : Math.max(availableWidth, naturalWidth)
    Controls.ScrollBar.horizontal.policy: wrapText ? Controls.ScrollBar.AlwaysOff : Controls.ScrollBar.AsNeeded

    Controls.TextArea {
        id: editor
        objectName: pane.editorName
        property bool syncing: false
        property bool initialized: false

        function resetSource() {
            const source = pane.note ? pane.note.source.replace(/\r\n?/g, "\n").replace(/^\uFEFF/, "") : ""
            syncing = true
            text = source
            cursorPosition = 0
            syncing = false
            Qt.callLater(pane.updateScrollWidth)
        }

        function syncSource() {
            if (inputMethodComposing)
                return
            const source = pane.note.source.replace(/\r\n?/g, "\n").replace(/^\uFEFF/, "")
            if (text === source)
                return
            const startOfDocument = !initialized || (cursorPosition === 0 && !selectedText.length)
            syncing = true
            if (initialized && pane.note.syncEditor)
                pane.note.syncEditor(textDocument, source)
            else
                text = source
            if (startOfDocument)
                cursorPosition = 0
            syncing = false
        }

        Component.onCompleted: {
            syncSource()
            initialized = true
        }
        onInputMethodComposingChanged: {
            if (!inputMethodComposing)
                syncSource()
        }
        Connections {
            target: pane.note
            function onChanged() { editor.syncSource() }
        }

        onContentWidthChanged: Qt.callLater(pane.updateScrollWidth)
        onTextChanged: {
            if (initialized && !syncing)
                pane.note.edit(text)
        }

        Keys.onReturnPressed: function(event) {
            event.accepted = false
            if (inputMethodComposing || event.modifiers !== Qt.NoModifier || selectedText.length)
                return
            const lineStart = text.lastIndexOf("\n", cursorPosition - 1) + 1
            const prefix = text.slice(lineStart, cursorPosition)
            const match = /^(\s*)([-+*]|\d{1,9}[.)])\s+(\[[ xX]\]\s+)?(.*)$/.exec(prefix)
            if (!match)
                return
            if (!match[4].trim()) {
                remove(lineStart, cursorPosition)
            } else {
                const number = /^(\d+)([.)])$/.exec(match[2])
                const marker = number ? String(Number(number[1]) + 1) + number[2] : match[2]
                insert(cursorPosition, "\n" + match[1] + marker + " " + (match[3] ? "[ ] " : ""))
            }
            event.accepted = true
        }

        width: pane.contentWidth
        padding: pane.inset
        readOnly: !!pane.note.readOnly
        persistentSelection: true
        selectByMouse: true
        background: null
        placeholderText: pane.prompt
        Accessible.name: pane.prompt
        textFormat: TextEdit.PlainText
        wrapMode: pane.wrapText ? TextEdit.Wrap : TextEdit.NoWrap
        font.family: "monospace"
        font.pointSize: pane.documentSize
    }
}
