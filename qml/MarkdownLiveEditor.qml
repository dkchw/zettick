import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ScrollView {
    id: pane
    objectName: "livePane"
    required property QtObject note
    required property real documentSize
    required property real monoSize
    required property bool wrapText
    required property real inset
    property string selectedText: ""
    readonly property real targetSize: Math.max(28, Kirigami.Units.gridUnit * 1.55)
    readonly property int blockCount: blockModel.count

    property int activeIndex: -1
    property int editStart: -1
    property int editEnd: -1
    property string editText: ""
    property int pendingCursor: -1

    contentWidth: availableWidth
    Controls.ScrollBar.horizontal.policy: Controls.ScrollBar.AlwaysOff

    ListModel { id: blockModel }

    function syncBlocks() {
        const next = pane.note && pane.note.blocks ? pane.note.blocks : []
        while (blockModel.count > next.length)
            blockModel.remove(blockModel.count - 1)
        for (let i = 0; i < next.length; ++i) {
            const entry = {
                start: next[i].start,
                end: next[i].end,
                html: next[i].html,
                raw: next[i].raw,
                rendered: next[i].rendered
            }
            if (i < blockModel.count)
                blockModel.set(i, entry)
            else
                blockModel.append(entry)
        }
    }

    function updateInactiveBlocks() {
        const next = pane.note && pane.note.blocks ? pane.note.blocks : []
        if (next.length !== blockModel.count)
            return
        for (let i = 0; i < next.length; ++i) {
            if (i === pane.activeIndex)
                continue
            const current = blockModel.get(i)
            if (current.start === next[i].start && current.end === next[i].end) {
                blockModel.setProperty(i, "html", next[i].html)
                blockModel.setProperty(i, "raw", next[i].raw)
            }
        }
    }

    function deactivateBlock() {
        if (pane.activeIndex === -1)
            return
        pane.activeIndex = -1
        pane.editStart = -1
        pane.editEnd = -1
        pane.editText = ""
        pane.pendingCursor = -1
        pane.selectedText = ""
        pane.syncBlocks()
    }

    function activateBlock(index, cursorPos) {
        if (!pane.note || pane.note.readOnly || index < 0 || index >= blockModel.count)
            return
        if (pane.activeIndex === index)
            return
        if (pane.activeIndex !== -1)
            pane.syncBlocks()
        if (index >= blockModel.count)
            return
        const item = blockModel.get(index)
        pane.editStart = item.start
        pane.editEnd = item.end
        pane.editText = item.raw
        pane.pendingCursor = cursorPos >= 0 ? Math.min(cursorPos, item.raw.length) : item.raw.length
        pane.activeIndex = index
    }

    function activateTrailing() {
        if (!pane.note || pane.note.readOnly)
            return
        if (pane.activeIndex === -2)
            return
        if (pane.activeIndex !== -1) {
            pane.activeIndex = -1
            pane.syncBlocks()
        }
        pane.editStart = -1
        pane.editEnd = -1
        pane.editText = ""
        pane.pendingCursor = 0
        pane.activeIndex = -2
    }

    function handleActiveEdit(text) {
        if (!pane.note || pane.note.readOnly)
            return
        if (pane.activeIndex === -2 && pane.editStart < 0) {
            if (!text.length)
                return
            const res = pane.note.appendBlock(text)
            if (res.ok) {
                pane.editStart = res.start
                pane.editEnd = res.end
            }
            return
        }
        if (pane.editStart >= 0 && pane.editEnd >= pane.editStart) {
            const res = pane.note.replaceRange(pane.editStart, pane.editEnd, text)
            if (res.ok) {
                pane.editStart = res.start
                pane.editEnd = res.end
            }
        }
    }

    function blockDelegate(index) { return blockRepeater.itemAt(index) }
    function blockTaskControl(blockIndex, taskIndex) {
        const delegate = blockRepeater.itemAt(blockIndex)
        return delegate ? delegate.taskControl(taskIndex) : null
    }

    Component.onCompleted: syncBlocks()
    onNoteChanged: {
        activeIndex = -1
        editStart = -1
        editEnd = -1
        editText = ""
        pendingCursor = -1
        selectedText = ""
        syncBlocks()
    }
    onVisibleChanged: {
        if (!visible)
            deactivateBlock()
    }
    Connections {
        target: pane.note
        function onChanged() {
            if (pane.activeIndex === -1)
                pane.syncBlocks()
            else
                pane.updateInactiveBlocks()
        }
        function onReloaded() {
            pane.deactivateBlock()
            pane.syncBlocks()
        }
    }

    ColumnLayout {
        id: stack
        width: pane.availableWidth
        spacing: Kirigami.Units.smallSpacing

        Item { Layout.preferredHeight: Math.max(0, pane.inset - Kirigami.Units.smallSpacing) }

        Repeater {
            id: blockRepeater
            model: blockModel

            Item {
                id: row
                required property int index
                required property int start
                required property int end
                required property string html
                required property string raw
                required property bool rendered
                readonly property bool editing: pane.activeIndex === index
                Layout.fillWidth: true
                Layout.leftMargin: pane.inset
                Layout.rightMargin: pane.inset
                implicitHeight: editing ? inlineEditor.implicitHeight : renderedView.implicitHeight

                function taskControl(taskIndex) {
                    return renderedView.item ? renderedView.item.taskControl(taskIndex) : null
                }

                Loader {
                    id: renderedView
                    anchors.left: parent.left
                    anchors.right: parent.right
                    active: !row.editing
                    sourceComponent: Controls.TextArea {
                        id: blockPreview
                        objectName: "liveBlock" + row.index
                        property var taskRects: []
                        property string preparedHtml: ""
                        property real preparedGutter: 0

                        function taskControl(i) { return taskControls.itemAt(i) }
                        function measureTasks() {
                            const rects = []
                            for (let i = 0; i < taskModel.count; ++i)
                                rects.push(blockPreview.positionToRectangle(taskModel.get(i).position))
                            taskRects = rects
                        }
                        function scheduleMeasurement() { Qt.callLater(measureTasks) }
                        function updateBlock() {
                            const styled = "<html><head><style>"
                                + "a { color: " + palette.link + "; }"
                                + "h1 { font-size: " + (pane.documentSize * 1.5) + "pt; margin-top: 0px; margin-bottom: 6px; }"
                                + "h2 { font-size: " + (pane.documentSize * 1.15) + "pt; margin-top: 4px; margin-bottom: 2px; }"
                                + "p, li { line-height: 125%; }"
                                + "pre { font-family: monospace; }"
                                + "</style></head><body>" + row.html + "</body></html>"
                            if (preparedHtml === styled && preparedGutter === pane.targetSize)
                                return
                            preparedHtml = styled
                            preparedGutter = pane.targetSize
                            blockPreview.text = styled
                            const targets = pane.note.taskTargets
                                ? pane.note.taskTargets(blockPreview.textDocument, pane.targetSize) : []
                            while (taskModel.count > targets.length)
                                taskModel.remove(taskModel.count - 1)
                            for (let i = 0; i < targets.length; ++i) {
                                if (i < taskModel.count)
                                    taskModel.set(i, targets[i])
                                else
                                    taskModel.append(targets[i])
                            }
                            scheduleMeasurement()
                        }

                        Component.onCompleted: updateBlock()
                        Connections {
                            target: row
                            function onHtmlChanged() { blockPreview.updateBlock() }
                        }
                        Connections {
                            target: pane
                            function onDocumentSizeChanged() { Qt.callLater(blockPreview.updateBlock) }
                            function onTargetSizeChanged() { Qt.callLater(blockPreview.updateBlock) }
                            function onPaletteChanged() { Qt.callLater(blockPreview.updateBlock) }
                        }

                        width: renderedView.width
                        padding: 0
                        color: palette.text
                        background: null
                        readOnly: true
                        selectByMouse: false
                        wrapMode: TextEdit.Wrap
                        textFormat: TextEdit.RichText
                        font.pointSize: pane.documentSize
                        Accessible.name: row.raw
                        onWidthChanged: scheduleMeasurement()
                        onContentHeightChanged: scheduleMeasurement()
                        onFontChanged: scheduleMeasurement()
                        onVisibleChanged: scheduleMeasurement()

                        TapHandler {
                            onTapped: function(eventPoint) {
                                const link = blockPreview.linkAt(eventPoint.position.x, eventPoint.position.y)
                                if (/^(https?:|mailto:)/i.test(link)) {
                                    Qt.openUrlExternally(link)
                                    return
                                }
                                const pos = blockPreview.positionAt(eventPoint.position.x, eventPoint.position.y)
                                const mapped = blockPreview.length > 0
                                    ? Math.round((pos / blockPreview.length) * row.raw.length) : 0
                                pane.activateBlock(row.index, mapped)
                            }
                        }

                        Repeater {
                            id: taskControls
                            model: ListModel { id: taskModel }

                            Controls.CheckBox {
                                id: target
                                required property int index
                                objectName: "liveTask" + row.index + "_" + index
                                required property int position
                                required property string taskAction
                                required property string label
                                required property bool done
                                required property bool rtl
                                readonly property rect caret: blockPreview.taskRects[index] || Qt.rect(0, 0, 0, 0)
                                visible: caret.height > 0
                                x: rtl ? caret.x : Math.max(0, caret.x - width)
                                readonly property real center: caret.y + caret.height / 2
                                function midpoint(neighborIndex) {
                                    const neighbor = blockPreview.taskRects[neighborIndex]
                                    return neighbor ? (center + neighbor.y + neighbor.height / 2) / 2 : center
                                }
                                readonly property real startY: index > 0
                                    ? Math.max(center - pane.targetSize / 2, midpoint(index - 1))
                                    : center - pane.targetSize / 2
                                readonly property real endY: index + 1 < taskModel.count
                                    ? Math.min(center + pane.targetSize / 2, midpoint(index + 1))
                                    : center + pane.targetSize / 2
                                y: startY
                                width: pane.targetSize
                                height: Math.max(1, endY - startY)
                                checked: done
                                focusPolicy: Qt.StrongFocus
                                activeFocusOnTab: true
                                enabled: !pane.note.readOnly
                                Accessible.name: label || qsTr("Checklist task")
                                Keys.onSpacePressed: function(event) {
                                    if (!event.isAutoRepeat)
                                        pane.note.activateTask(taskAction)
                                    event.accepted = true
                                }
                                nextCheckState: function() {
                                    pane.note.activateTask(taskAction)
                                    return checked ? Qt.Checked : Qt.Unchecked
                                }
                                padding: 0
                                spacing: 0
                                text: ""
                                contentItem: Item {}
                                indicator: Rectangle {
                                    anchors.centerIn: parent
                                    width: Math.min(target.width - 4,
                                        Math.max(Kirigami.Units.iconSizes.small, target.caret.height * 0.85))
                                    height: width
                                    radius: Kirigami.Units.smallSpacing * 0.75
                                    border.width: target.visualFocus ? 2 : 1
                                    border.color: target.visualFocus || target.hovered
                                        ? target.palette.highlight : target.palette.text
                                    color: target.checked ? target.palette.highlight : target.palette.base
                                    Kirigami.Icon {
                                        anchors.centerIn: parent
                                        width: parent.width - 2
                                        height: width
                                        source: "checkmark-symbolic"
                                        visible: target.checked
                                        color: target.palette.highlightedText
                                    }
                                }
                                background: Rectangle {
                                    color: "transparent"
                                    radius: Kirigami.Units.smallSpacing
                                    border.width: target.visualFocus ? 2 : 0
                                    border.color: target.palette.highlight
                                }
                            }
                        }
                    }
                }

                Loader {
                    id: inlineEditor
                    anchors.left: parent.left
                    anchors.right: parent.right
                    active: row.editing
                    sourceComponent: Controls.TextArea {
                        id: editor
                        objectName: "liveActiveEditor"
                        property bool ready: false
                        Component.onCompleted: {
                            text = pane.editText
                            ready = true
                            cursorPosition = pane.pendingCursor >= 0
                                ? Math.min(pane.pendingCursor, text.length) : text.length
                            Qt.callLater(() => editor.forceActiveFocus())
                        }
                        onTextChanged: {
                            if (ready)
                                pane.handleActiveEdit(text)
                        }
                        onSelectedTextChanged: pane.selectedText = selectedText
                        Keys.onEscapePressed: function(event) {
                            Qt.callLater(pane.deactivateBlock)
                            event.accepted = true
                        }
                        Keys.onUpPressed: function(event) {
                            if (!inputMethodComposing && event.modifiers === Qt.NoModifier
                                    && row.index > 0
                                    && (text.indexOf("\n") === -1 || cursorPosition <= text.indexOf("\n"))) {
                                const targetIndex = row.index - 1
                                Qt.callLater(() => pane.activateBlock(targetIndex, -1))
                                event.accepted = true
                            } else {
                                event.accepted = false
                            }
                        }
                        Keys.onDownPressed: function(event) {
                            if (!inputMethodComposing && event.modifiers === Qt.NoModifier
                                    && row.index + 1 < blockModel.count
                                    && cursorPosition > text.lastIndexOf("\n")) {
                                const targetIndex = row.index + 1
                                Qt.callLater(() => pane.activateBlock(targetIndex, 0))
                                event.accepted = true
                            } else {
                                event.accepted = false
                            }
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
                        width: inlineEditor.width
                        padding: Kirigami.Units.smallSpacing
                        readOnly: !!pane.note.readOnly
                        persistentSelection: true
                        selectByMouse: true
                        textFormat: TextEdit.PlainText
                        wrapMode: pane.wrapText ? TextEdit.Wrap : TextEdit.NoWrap
                        font.family: "monospace"
                        font.pointSize: pane.monoSize
                        Accessible.name: qsTr("Active Markdown block")
                        background: Rectangle {
                            color: palette.base
                            border.width: 1
                            border.color: palette.highlight
                            radius: Kirigami.Units.smallSpacing
                        }
                    }
                }
            }
        }

        Loader {
            id: trailingEditor
            Layout.fillWidth: true
            Layout.leftMargin: pane.inset
            Layout.rightMargin: pane.inset
            active: pane.activeIndex === -2 || (blockModel.count === 0 && !pane.note.readOnly)
            sourceComponent: Controls.TextArea {
                id: emptyEditor
                objectName: "liveTrailingEditor"
                property bool ready: false
                Component.onCompleted: {
                    ready = true
                    if (pane.activeIndex === -2)
                        Qt.callLater(() => emptyEditor.forceActiveFocus())
                }
                onActiveFocusChanged: {
                    if (activeFocus && pane.activeIndex === -1 && blockModel.count === 0)
                        pane.activateTrailing()
                }
                onTextChanged: {
                    if (ready && pane.activeIndex === -2)
                        pane.handleActiveEdit(text)
                    else if (ready && text.length > 0 && blockModel.count === 0) {
                        pane.activateTrailing()
                        pane.handleActiveEdit(text)
                    }
                }
                onSelectedTextChanged: pane.selectedText = selectedText
                Keys.onEscapePressed: function(event) {
                    Qt.callLater(pane.deactivateBlock)
                    event.accepted = true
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
                padding: Kirigami.Units.smallSpacing
                background: pane.activeIndex === -2 ? activeFrame : null
                placeholderText: blockModel.count === 0
                    ? qsTr("Write Markdown or a checklist…") : qsTr("New block…")
                Accessible.name: qsTr("New Markdown block")
                selectByMouse: true
                textFormat: TextEdit.PlainText
                wrapMode: pane.wrapText ? TextEdit.Wrap : TextEdit.NoWrap
                font.family: "monospace"
                font.pointSize: pane.monoSize
                Component {
                    id: activeFrame
                    Rectangle {
                        color: palette.base
                        border.width: 1
                        border.color: palette.highlight
                        radius: Kirigami.Units.smallSpacing
                    }
                }
            }
        }

        Item {
            id: tailSpace
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(Kirigami.Units.gridUnit * 4, pane.availableHeight * 0.25)
            TapHandler {
                onTapped: {
                    if (pane.activeIndex !== -1)
                        pane.deactivateBlock()
                    else if (blockModel.count > 0)
                        pane.activateTrailing()
                }
            }
        }
    }
}
