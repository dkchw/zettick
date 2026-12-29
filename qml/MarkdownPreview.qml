import QtQuick
import QtQuick.Controls as Controls
import org.kde.kirigami as Kirigami

Controls.ScrollView {
    id: pane
    required property QtObject note
    required property real documentSize
    required property real inset
    property alias selectedText: preview.selectedText
    readonly property real targetSize: Math.max(28, Kirigami.Units.gridUnit * 1.55)

    objectName: "previewPane"
    contentWidth: availableWidth
    Controls.ScrollBar.horizontal.policy: Controls.ScrollBar.AlwaysOff

    function taskControl(index) { return taskControls.itemAt(index) }

    property var taskRects: []
    function measureTasks() {
        const rects = []
        for (let i = 0; i < taskModel.count; ++i)
            rects.push(preview.positionToRectangle(taskModel.get(i).position))
        taskRects = rects
    }
    function scheduleMeasurement() { Qt.callLater(measureTasks) }

    function revealTarget(target) {
        const viewport = contentItem
        if (target.y < viewport.contentY)
            viewport.contentY = target.y
        else if (target.y + target.height > viewport.contentY + availableHeight)
            viewport.contentY = target.y + target.height - availableHeight
    }

    function updatePreview() {
        const previousStart = preview.selectionStart
        const previousEnd = preview.selectionEnd
        const selection = preview.selectedText
        const scroll = contentItem.contentY
        const html = "<html><head><style>"
            + "a { color: " + palette.link + "; }"
            + "h1 { font-size: " + (documentSize * 1.5) + "pt; margin-top: 0px; margin-bottom: 12px; }"
            + "h2 { font-size: " + (documentSize * 1.15) + "pt; margin-top: 14px; margin-bottom: 6px; }"
            + "p, li { line-height: 125%; }"
            + "</style></head><body>" + note.preview + "</body></html>"
        if (preparedHtml === html && preparedGutter === targetSize)
            return
        preparedHtml = html
        preparedGutter = targetSize
        preview.text = html
        const targets = note.taskTargets ? note.taskTargets(preview.textDocument, targetSize) : []

        if (selection.length && previousStart >= 0 && previousEnd <= preview.length
                && preview.getText(previousStart, previousEnd) === selection)
            preview.select(previousStart, previousEnd)
        else
            preview.deselect()
        contentItem.contentY = Math.max(contentItem.originY,
                Math.min(scroll, contentItem.originY + Math.max(0, contentHeight - availableHeight)))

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

    property string preparedHtml
    property real preparedGutter: 0
    property bool ready: false
    Component.onCompleted: {
        ready = true
        updatePreview()
    }
    onNoteChanged: {
        if (ready) {
            preparedHtml = ""
            updatePreview()
        }
    }
    onDocumentSizeChanged: Qt.callLater(updatePreview)
    onTargetSizeChanged: Qt.callLater(updatePreview)
    onPaletteChanged: Qt.callLater(updatePreview)
    Connections {
        target: pane.note
        function onChanged() { pane.updatePreview() }
    }

    Controls.TextArea {
        id: preview
        objectName: "markdownPreview"
        width: pane.contentWidth
        padding: pane.inset
        color: palette.text
        persistentSelection: true
        background: null
        readOnly: true
        selectByMouse: true
        wrapMode: TextEdit.Wrap
        textFormat: TextEdit.RichText
        font.pointSize: pane.documentSize
        Accessible.name: qsTr("Rendered checklist")
        onWidthChanged: pane.scheduleMeasurement()
        onContentHeightChanged: pane.scheduleMeasurement()
        onContentWidthChanged: pane.scheduleMeasurement()
        onFontChanged: pane.scheduleMeasurement()
        onVisibleChanged: pane.scheduleMeasurement()
        onLinkActivated: function(link) {
            if (/^(https?:|mailto:)/i.test(link))
                Qt.openUrlExternally(link)
        }

        Repeater {
            id: taskControls
            model: ListModel { id: taskModel }

            Controls.CheckBox {
                id: target
                required property int index
                objectName: "taskTarget" + index
                required property int position
                required property string taskAction
                required property string label
                required property bool done
                readonly property rect caret: pane.taskRects[index] || Qt.rect(0, 0, 0, 0)
                visible: caret.height > 0
                required property bool rtl
                x: rtl
                    ? caret.x : Math.max(0, caret.x - width)
                readonly property real center: caret.y + caret.height / 2
                function midpoint(index) {
                    const neighbor = pane.taskRects[index]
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
                onActiveFocusChanged: if (activeFocus) pane.revealTarget(target)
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
                    width: Math.min(target.width - 4, Math.max(Kirigami.Units.iconSizes.small, target.caret.height * 0.85))
                    height: width
                    radius: Kirigami.Units.smallSpacing * 0.75
                    border.width: target.visualFocus ? 2 : 1
                    border.color: target.visualFocus || target.hovered ? target.palette.highlight : target.palette.text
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
