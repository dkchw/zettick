import QtQuick
import QtTest
import "../../qml"

TestCase {
    name: "NoteWindow"
    when: windowShown

    QtObject {
        id: mock
        property string fileName: "note.md"
        property string source: "# Notes"
        property string preview: "<h1>Notes</h1>"
        property var blocks: [{start: 0, end: 7, html: "<h1>Notes</h1>", raw: "# Notes", rendered: true}]
        property var history: []
        property string status: ""
        property int completed: 0
        property int total: 0
        property bool conflict: false
        property bool dirty: false
        property bool readOnly: false
        signal changed()
        signal reloaded()
        function edit(value) { source = value; changed() }
        function replaceRange(s, e, t) { source = t; changed(); return {ok: true, start: 0, end: t.length} }
        function appendBlock(t) { source = t; changed(); return {ok: true, start: 0, end: t.length} }
        function flush() { return true }
        function saveSnapshot() { return true }
        function historyContent() { return "" }
        function restoreSnapshot() { return false }
    }

    QtObject {
        id: extra
        property string fileName: "additional.md"
        property string source: "Supplementary notes"
        property string preview: "<p>Supplementary notes</p>"
        property var blocks: [{start: 0, end: 19, html: "<p>Supplementary notes</p>", raw: "Supplementary notes", rendered: true}]
        property var history: []
        property string status: ""
        property int completed: 0
        property int total: 0
        property bool conflict: false
        property bool dirty: false
        property bool readOnly: false
        signal changed()
        signal reloaded()
        function edit(value) { source = value; changed() }
        function replaceRange(s, e, t) { source = t; changed(); return {ok: true, start: 0, end: t.length} }
        function appendBlock(t) { source = t; changed(); return {ok: true, start: 0, end: t.length} }
        function flush() { return true }
        function saveSnapshot() { return true }
        function historyContent() { return "" }
        function restoreSnapshot() { return false }
    }

    QtObject {
        id: appearance
        property string directory: "/tmp/zettick-fixture"
        property int monoSize: 0
        property bool wrapCompanion: true
        property bool managed: false
        property bool autostartManaged: true
        property bool trayEnabled: true
        property bool autostart: false
        property string startupAction: "tray"
        property string primaryAction: "toggle"
        property string minimizeAction: "normal"
        property string closeAction: "tray"
        property int noteSize: 13
        property int interfaceSize: 11
        property bool wrapText: true
    }

    NoteWindow { id: window; note: mock; settings: appearance }
    Component { id: realStackWindow; NoteWindow { note: testRepository.activeNote; repository: testRepository; settings: appearance } }

    function cleanup() {
        findChild(window, "preferences").close()
        findChild(window, "historyDialog").close()
        findChild(window, "aboutDialog").close()
        window.height = 600
        window.mode = 0
    }

    function test_writeFromEmptyNote() {
        const original = mock.source
        try {
            mock.edit("")
            window.mode = 1
            window.requestActivate()
            tryCompare(window, "active", true)
            const prompt = findChild(window, "emptyNotePrompt")
            tryCompare(prompt, "visible", true)
            const button = prompt.children.find(child => child.action === prompt.helpfulAction)
            verify(button)
            waitForRendering(button)
            mouseClick(button)
            tryCompare(window, "mode", 2)
            const editor = findChild(window, "markdownEditor")
            tryCompare(editor, "activeFocus", true)
            verify(nativeEvidence.pressSpace(editor))
            tryCompare(mock, "source", " ")
        } finally {
            mock.edit(original)
        }
    }

    function test_modes() {
        const selector = findChild(window, "modeSelector")
        const menu = findChild(selector, "modeChoices")
        const live = findChild(window, "livePane")
        const editor = findChild(window, "markdownEditor")
        const preview = findChild(window, "markdownPreview")
        compare(window.mode, 0)
        verify(live.visible)
        verify(!preview.visible)
        verify(!editor.visible)
        window.width = 900
        tryCompare(selector, "visible", true)
        waitForRendering(selector)
        selector.click()
        tryCompare(menu, "opened", true)
        mouseClick(menu.itemAt(1))
        tryCompare(window, "mode", 1)
        verify(preview.visible)
        verify(!editor.visible)
        selector.click()
        tryCompare(menu, "opened", true)
        mouseClick(menu.itemAt(2))
        tryCompare(window, "mode", 2)
        verify(editor.visible)
        verify(!preview.visible)

        window.mode = 1
        mouseDoubleClickSequence(preview)
        compare(window.mode, 1)
        verify(!editor.visible)
    }

    function test_compactModesAndSettings() {
        window.width = 240
        window.height = 180
        window.requestActivate()
        tryCompare(window, "active", true)
        const button = findChild(window, "modeSelector")
        tryCompare(button, "visible", true)
        tryCompare(window, "height", 180)
        const menu = findChild(button, "modeChoices")
        // Allow the compositor's resize before delivering window-relative mouse input.
        tryVerify(() => window.contentItem.width === 240 && button.width > 0)
        waitForRendering(button)
        button.click()
        tryCompare(menu, "opened", true)
        compare(menu.count, 3)
        compare(menu.itemAt(0).text, qsTr("Auto"))
        compare(menu.itemAt(1).text, qsTr("Read"))
        compare(menu.itemAt(2).text, qsTr("Edit"))
        mouseClick(menu.itemAt(2))
        tryCompare(window, "mode", 2)
        window.openSettings()
        const prefs = findChild(window, "preferences")
        tryCompare(prefs, "visible", true)
        tryVerify(() => prefs.height >= 300, 2000, "Settings needs an independent readable height")
        compare(prefs.transientParent, window)
        prefs.close()
        window.height = 600
        window.mode = 0
    }

    function test_toolbarSizing() {
        const selector = findChild(window, "modeSelector")
        const pdfSelector = findChild(window, "pdfSelector")
        const historyBtn = findChild(window, "historyButton")
        const overflowBtn = findChild(window, "overflowButton")
        const settingsBtn = findChild(window, "settingsButton")
        verify(findChild(window, "noteModes") === null)
        for (const width of [240, 360, 600, 900]) {
            window.width = width
            tryCompare(window.header, "width", width)
            tryVerify(() => selector.visible && pdfSelector.visible && historyBtn.visible && overflowBtn.visible)
            verify(historyBtn.enabled)
            verify(settingsBtn.visible && settingsBtn.enabled)
            // Mode and PDF dropdowns share the exact same width and height and stay centered.
            fuzzyCompare(selector.width, pdfSelector.width, 1)
            fuzzyCompare(selector.height, pdfSelector.height, 1)
            verify(selector.height >= 26)
            const centerLeft = selector.mapToItem(window.header, 0, 0).x
            const centerRight = pdfSelector.mapToItem(window.header, pdfSelector.width, 0).x
            fuzzyCompare((centerLeft + centerRight) / 2, window.header.width / 2, 2)
            verify(centerLeft >= historyBtn.mapToItem(window.header, historyBtn.width, 0).x - 1)
            verify(centerRight <= overflowBtn.mapToItem(window.header, 0, 0).x + 1)
        }
        window.width = 240
        waitForRendering(historyBtn)
        mouseClick(historyBtn)
        const historyDialog = findChild(window, "historyDialog")
        tryCompare(historyDialog, "visible", true)
        historyDialog.close()
    }

    function test_settings() {
        window.width = 360
        window.mode = 1
        findChild(window, "markdownPreview").deselect()
        const gear = findChild(window, "settingsButton")
        mouseClick(gear)
        const dialog = findChild(window, "preferences")
        tryCompare(dialog, "visible", true)
        tryCompare(dialog, "active", true)
        waitForRendering(dialog.contentItem)
        verify(nativeEvidence.capture(dialog, "settings"))
        dialog.close()
    }

    function test_aboutDialogFromMinimumSize() {
        window.width = 240
        window.height = 180
        window.requestActivate()
        tryCompare(window, "active", true)
        const button = findChild(window, "overflowButton")
        tryVerify(() => window.contentItem.width === 240 && button.width > 0)
        waitForRendering(button)
        mouseClick(button)
        const menu = findChild(button, "overflowMenu")
        tryCompare(menu, "opened", true)
        const aboutAction = findChild(window, "aboutAction")
        tryCompare(aboutAction, "visible", true)
        mouseClick(aboutAction)
        const about = findChild(window, "aboutDialog")
        tryCompare(about, "visible", true)
        tryVerify(() => about.height >= 200, 2000, "About dialog needs an independent readable height")
        compare(about.transientParent, window)
        const version = findChild(about, "aboutVersion")
        verify(Qt.application.version.length > 0)
        compare(version.text, qsTr("Version %1").arg(Qt.application.version))
        about.close()
    }

    function test_liveEditorAndHistory() {
        const created1 = testRepository.createNote("Alpha")
        compare(created1, "Alpha.md")
        testRepository.activeNote.edit("# First\n\nSecond paragraph")
        verify(testRepository.flush())
        const created2 = testRepository.createNote("Beta")
        compare(created2, "Beta.md")
        testRepository.activeNote.edit("Second note text")
        verify(testRepository.flush())
        verify(testRepository.openNote("Alpha.md"))

        const realWindow = createTemporaryObject(realStackWindow, null)
        realWindow.requestActivate()
        tryCompare(realWindow, "active", true)
        const live = findChild(realWindow, "livePane")
        tryCompare(live, "visible", true)
        tryCompare(live, "blockCount", 2)

        // Click first block to edit inline and commit with deactivateBlock.
        const firstBlock = findChild(live, "liveBlock0")
        verify(firstBlock)
        waitForRendering(firstBlock)
        mouseClick(firstBlock)
        tryCompare(live, "activeIndex", 0)
        let activeEditor = null
        tryVerify(() => { activeEditor = findChild(live, "liveActiveEditor"); return activeEditor !== null })
        tryCompare(activeEditor, "activeFocus", true)
        activeEditor.text = "# Edited"
        verify(testRepository.activeNote.source.startsWith("# Edited\n"))
        live.deactivateBlock()
        tryCompare(live, "activeIndex", -1)
        verify(testRepository.flush())

        // Open Notes & history dialog: verify Open folder, Save snapshot, Restore, Switch, Rename, Delete.
        const historyBtn = findChild(realWindow, "historyButton")
        mouseClick(historyBtn)
        const history = findChild(realWindow, "historyDialog")
        tryCompare(history, "visible", true)
        tryCompare(history, "active", true)
        const openFolderBtn = findChild(history, "openNotesFolderButton")
        verify(openFolderBtn.visible && openFolderBtn.enabled)
        verify(findChild(history, "renameNoteButton").enabled)
        verify(findChild(history, "deleteNoteButton").enabled)

        const previousTop = testRepository.activeNote.history.length ? testRepository.activeNote.history[0].id : ""
        const saveBtn = findChild(history, "saveSnapshotButton")
        waitForRendering(saveBtn)
        mouseClick(saveBtn)
        tryVerify(() => testRepository.activeNote.history.length >= 1
            && testRepository.activeNote.history[0].id !== previousTop)
        const savedId = testRepository.activeNote.history[0].id
        tryCompare(history, "selectedId", savedId)
        testRepository.activeNote.edit("# Changed later")
        verify(testRepository.flush())
        const restoreBtn = findChild(history, "restoreSnapshotButton")
        tryCompare(restoreBtn, "enabled", true)
        mouseClick(restoreBtn)
        tryCompare(testRepository.activeNote, "source", "# Edited\n\nSecond paragraph")

        // Switch to Beta.md via the Notes list and verify Read and Edit both update.
        verify(testRepository.openNote("Beta.md"))
        history.close()
        realWindow.mode = 1
        const preview = findChild(realWindow, "markdownPreview")
        tryVerify(() => preview.text.includes("Second note text"))
        realWindow.mode = 2
        const editor = findChild(realWindow, "markdownEditor")
        tryCompare(editor, "text", "Second note text")

        // Rename and delete via repository API from active state.
        compare(testRepository.renameNote("Beta.md", "Gamma"), "Gamma.md")
        compare(testRepository.activeName, "Gamma.md")
        verify(testRepository.deleteNote("Gamma.md"))
        compare(testRepository.activeName, "Alpha.md")
        verify(testRepository.activeNote.source.startsWith("# Edited"))
        realWindow.close()
    }

    function test_wrapToWindow() {
        window.mode = 1
        window.width = 300
        mock.preview = "<p>" + "LongUnbrokenMarkdownText".repeat(12) + "</p>"
        mock.changed()
        const pane = findChild(window, "previewPane")
        const preview = findChild(window, "markdownPreview")
        tryCompare(preview, "wrapMode", TextEdit.Wrap)
        tryCompare(pane, "contentWidth", pane.availableWidth)
        window.mode = 2
        const editor = findChild(window, "markdownEditor")
        editor.text = "LongUnbrokenMarkdownText".repeat(12)
        tryCompare(editor, "wrapMode", TextEdit.Wrap)
        appearance.wrapText = false
        tryCompare(editor, "wrapMode", TextEdit.NoWrap)
        tryVerify(() => editor.width > pane.availableWidth)
        appearance.wrapText = true
        tryCompare(editor, "wrapMode", TextEdit.Wrap)
    }
}
