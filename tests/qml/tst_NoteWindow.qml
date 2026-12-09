import QtQuick
import QtTest
import "../../qml"

TestCase {
    name: "NoteWindow"
    when: windowShown

    QtObject {
        id: mock
        property string source: "# Notes"
        property string preview: "<h1>Notes</h1>"
        property string status: ""
        property int completed: 0
        property int total: 0
        property bool conflict: false
        property bool dirty: false
        signal changed()
        function edit(value) { source = value; changed() }
        function flush() { return true }
    }

    QtObject {
        id: extra
        property string source: "Supplementary notes"
        property string status: ""
        property bool conflict: false
        property bool dirty: false
        signal changed()
        function edit(value) { source = value; changed() }
        function flush() { return true }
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

    NoteWindow { id: window; note: mock; additional: extra; settings: appearance }

    function cleanup() {
        findChild(window, "preferences").close()
        window.height = 600
        window.mode = 0
        window.companionVisible = false
    }

    function test_writeFromEmptyNote() {
        const original = mock.source
        try {
            mock.edit("")
            window.requestActivate()
            tryCompare(window, "active", true)
            const prompt = findChild(window, "emptyNotePrompt")
            tryCompare(prompt, "visible", true)
            const button = prompt.children.find(child => child.action === prompt.helpfulAction)
            verify(button)
            waitForRendering(button)
            mouseClick(button)
            tryCompare(window, "mode", 1)
            const editor = findChild(window, "markdownEditor")
            tryCompare(editor, "activeFocus", true)
            verify(nativeEvidence.pressSpace(editor))
            tryCompare(mock, "source", " ")
        } finally {
            mock.edit(original)
        }
    }

    function test_modes() {
        const modes = findChild(window, "noteModes")
        const editor = findChild(window, "markdownEditor")
        const preview = findChild(window, "markdownPreview")
        verify(preview.visible)
        verify(!editor.visible)
        window.width = 900
        tryCompare(modes, "visible", true)
        waitForRendering(modes)
        mouseClick(modes.itemAt(1))
        tryCompare(window, "mode", 1)
        verify(editor.visible)
        verify(!preview.visible)
        mouseClick(modes.itemAt(2))
        tryCompare(window, "mode", 2)
        verify(editor.visible)
        verify(preview.visible)
        const additionalEditor = findChild(window, "additionalEditor")
        verify(!additionalEditor.visible)
        const companionButton = findChild(window, "companionButton")
        mouseClick(companionButton)
        tryCompare(additionalEditor, "visible", true)
        compare(companionButton.checked, true)
        compare(window.mode, 2)
        compare(additionalEditor.text, "Supplementary notes")
        additionalEditor.text = "Edited separately"
        compare(extra.source, "Edited separately")
        compare(mock.source, "# Notes")
        mouseClick(companionButton)
        tryCompare(additionalEditor, "visible", false)
        compare(companionButton.checked, false)

        window.mode = 0
        mouseDoubleClickSequence(preview)
        compare(window.mode, 0)
        verify(!editor.visible)
    }

    function test_compactModesAndSettings() {
        window.width = 240
        window.height = 180
        window.requestActivate()
        tryCompare(window, "active", true)
        const button = findChild(window, "compactModes")
        tryCompare(button, "visible", true)
        tryCompare(window, "height", 180)
        const menu = findChild(button, "modeChoices")
        // Allow the compositor's resize before delivering window-relative mouse input.
        tryVerify(() => window.contentItem.width === 240 && button.width > 0)
        waitForRendering(button)
        button.click()
        tryCompare(menu, "opened", true)
        compare(menu.count, 3)
        mouseClick(menu.itemAt(1))
        tryCompare(window, "mode", 1)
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
        const tabs = findChild(window, "noteModes")
        const companion = findChild(window, "companionButton")
        let previousWidth = 0
        for (const width of [360, 600, 900]) {
            window.width = width
            tryCompare(window.header, "width", width)
            tryCompare(tabs, "visible", true)
            tryVerify(() => tabs.itemAt(0).width > previousWidth)
            const first = tabs.itemAt(0)
            for (let i = 1; i < tabs.count; ++i)
                fuzzyCompare(tabs.itemAt(i).width, first.width, 1)
            verify(first.width >= 52)
            verify(first.height >= 32)
            verify(companion.visible && companion.enabled)
            previousWidth = first.width
        }
        window.width = 240
        tryCompare(tabs, "visible", false)
        waitForRendering(companion)
        mouseClick(companion)
        tryCompare(window, "companionVisible", true)
        compare(window.mode, 0)
    }

    function test_settings() {
        window.width = 360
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

    function test_wrapToWindow() {
        window.mode = 0
        window.width = 300
        mock.preview = "<p>" + "LongUnbrokenMarkdownText".repeat(12) + "</p>"
        mock.changed()
        const pane = findChild(window, "previewPane")
        const preview = findChild(window, "markdownPreview")
        tryCompare(preview, "wrapMode", TextEdit.Wrap)
        tryCompare(pane, "contentWidth", pane.availableWidth)
        window.mode = 1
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
