import QtQuick
import QtTest
import "../../qml"

TestCase {
    name: "Checkbox"
    when: windowShown

    NoteWindow {
        id: noteWindow
        note: fixture
    }

    Component { id: savedWindow; NoteWindow { note: fixture } }

    function test_openSavedChecklist() {
        fixture.edit("# Study checklist\n\n## Before the seminar\n\n- [ ] Read the chapter on memory\n- [x] Review the worked example\n- [ ] Compare your answer with the notes\n  - [ ] Mark the step that needs another look\n\n## Bring along\n\n- The practice questions\n- Your annotated copy")
        verify(fixture.flush())
        const opened = createTemporaryObject(savedWindow, null)
        const pane = findChild(opened, "previewPane")
        const preview = findChild(opened, "markdownPreview")
        opened.requestActivate()
        tryCompare(opened, "active", true)
        waitForRendering(preview)
        const nested = pane.taskControl(3)
        tryVerify(() => nested.visible && nested.caret.x === preview.positionToRectangle(nested.position).x
            && nested.caret.y === preview.positionToRectangle(nested.position).y)
        const previous = pane.taskControl(2)
        verify(nested.x > previous.x && nested.y >= previous.y + previous.height)
        const point = nested.mapToItem(preview, nested.width / 2, nested.height / 2)
        mouseClick(preview, point.x, point.y)
        verify(fixture.source.includes("- [x] Mark the step"))
        opened.close()
    }

    function test_interaction() {
        fixture.edit("# Study checklist\n\n- [ ] First task\n  - [ ] Nested task\n- [x] Finished task\n\nOrdinary text is selectable.")
        verify(fixture.flush())
        const pane = findChild(noteWindow, "previewPane")
        tryVerify(() => pane.taskControl(0) !== null, 2000, fixture.preview)
        const first = pane.taskControl(0)
        const second = pane.taskControl(1)
        verify(first)
        verify(second)
        verify(first.width >= 28)
        tryVerify(() => first.visible && first.height >= 28)
        const preview = findChild(noteWindow, "markdownPreview")
        // Use viewport coordinates so this also checks that the visual box is hit-testable.
        noteWindow.requestActivate()
        tryCompare(noteWindow, "active", true)
        waitForRendering(preview)
        const label = preview.positionToRectangle(first.position + 3)
        mouseDoubleClickSequence(preview, label.x, label.y + label.height / 2)
        compare(fixture.completed, 1)
        compare(preview.selectedText, "First")
        compare(first.Accessible.name, "First task")
        compare(first.checked, false)
        const point = first.mapToItem(preview, first.width / 2, first.height / 2)
        mouseClick(preview, point.x, point.y)
        compare(fixture.completed, 2)
        verify(fixture.source.includes("- [x] First task"))
        compare(first.checked, true)

        noteWindow.mode = 2
        noteWindow.requestActivate()
        tryCompare(noteWindow, "active", true)
        second.forceActiveFocus(Qt.TabFocusReason)
        tryCompare(second, "activeFocus", true)
        verify(nativeEvidence.pressSpace(second))
        tryCompare(fixture, "completed", 3)
        compare(second.checked, true)
        const editor = findChild(noteWindow, "markdownEditor")
        verify(editor.text.includes("- [x] Nested task"))
        verify(editor.canUndo)
        editor.undo()
        verify(fixture.source.includes("- [ ] Nested task"))
        compare(fixture.completed, 2)
    }

    function test_widthEvidence() {
        fixture.edit("# Study checklist\n\n## Review\n\n- [ ] Read the chapter\n  - [x] Check the worked example\n- [ ] Write a short summary and compare it against the practice questions\n\nA regular bullet list follows.\n\n- Reference material\n")
        verify(fixture.flush())
        for (const width of [240, 360, 600, 900]) {
            noteWindow.mode = width >= 600 ? 2 : 0
            noteWindow.width = width
            tryCompare(noteWindow, "width", width)
            noteWindow.contentItem.forceActiveFocus(Qt.OtherFocusReason)
            waitForRendering(findChild(noteWindow, "markdownPreview"))
            const name = (width >= 600 ? "split-" : "read-") + width
            tryVerify(() => {
                noteWindow.width = width
                return nativeEvidence.capture(noteWindow, name, width)
            }, 4000, name)
        }
    }
}
