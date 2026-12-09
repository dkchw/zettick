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
    property int mode: 0
    property bool companionVisible: false
    property real splitRatio: 0.5
    property real companionRatio: 0.34
    readonly property bool empty: !note.source.trim().length
    readonly property real inset: Kirigami.Units.largeSpacing + Kirigami.Units.smallSpacing
    readonly property real noteFontSize: settings && settings.noteSize > 0
        ? settings.noteSize : settings && settings.systemFontSize ? settings.systemFontSize : font.pointSize
    readonly property real monoFontSize: settings && settings.monoSize > 0
        ? settings.monoSize : noteFontSize
    readonly property bool wrapText: settings ? settings.wrapText : true
    readonly property bool wrapCompanion: settings && settings.wrapCompanion !== undefined
        ? settings.wrapCompanion : true
    property Item selectionPane
    readonly property string selectedText: selectionPane && selectionPane.visible ? selectionPane.selectedText : ""

    title: qsTr("Zettick")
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
        root.mode = index
        if (index === 1)
            markdownSource.focusEditor()
    }

    function openSettings() { preferences.openSettings() }

    header: NoteToolbar {
        id: toolbar
        mode: root.mode
        hasCompanion: !!root.additional
        companionVisible: root.companionVisible
        canCopy: !root.empty
        hasUnfinished: root.note.completed < root.note.total
        hasSelection: !!root.selectedText.length
        onSelectMode: index => root.selectMode(index)
        onToggleCompanion: root.companionVisible = !root.companionVisible
        hasPdfTools: !!root.pdfTools
        onOpenPdfTools: pdfWindow.present()
        onOpenSettings: root.openSettings()
        onCopySource: root.note.copySource()
        onCopySelection: root.note.copySelection(root.selectedText)
        onCopyUnfinished: root.note.copyUnfinished()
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

    Shortcut {
        sequence: "Ctrl+E"
        onActivated: root.selectMode(root.mode === 1 ? 0 : 1)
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

    component PaneHeading: Controls.Label {
        Layout.fillWidth: true
        leftPadding: root.inset
        topPadding: Kirigami.Units.smallSpacing
        bottomPadding: Kirigami.Units.smallSpacing
        font.weight: Font.DemiBold
        color: palette.windowText
        background: Rectangle { color: root.palette.window }
    }

    component PaneSplitter: Controls.SplitView {
        id: splitter
        required property Item primary
        property real ratio: 0.5
        signal ratioEdited(real ratio)
        readonly property bool vertical: orientation === Qt.Vertical
        readonly property real primaryLength: vertical ? primary.height : primary.width
        readonly property real viewLength: vertical ? height : width
        clip: true
        function applyRatio() {
            if (resizing || viewLength <= 0)
                return
            if (vertical)
                primary.Controls.SplitView.preferredHeight = Math.round(viewLength * ratio)
            else
                primary.Controls.SplitView.preferredWidth = Math.round(viewLength * ratio)
        }
        onViewLengthChanged: applyRatio()
        onOrientationChanged: applyRatio()
        onRatioChanged: applyRatio()
        onResizingChanged: {
            if (!resizing && viewLength > 0)
                ratioEdited(Math.max(0.15, Math.min(0.85, primaryLength / viewLength)))
        }
        Component.onCompleted: applyRatio()
        handle: Rectangle {
            implicitWidth: Kirigami.Units.smallSpacing + 4
            implicitHeight: Kirigami.Units.smallSpacing + 4
            color: Controls.SplitHandle.hovered || Controls.SplitHandle.pressed
                ? root.palette.highlight : root.palette.window
            Rectangle {
                anchors.centerIn: parent
                width: splitter.vertical ? parent.width : 1
                height: splitter.vertical ? 1 : parent.height
                color: root.palette.mid
            }
        }
    }

    PaneSplitter {
        anchors.top: banner.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        primary: documentPanes
        ratio: root.companionVisible ? 1 - root.companionRatio : 1
        orientation: width >= Kirigami.Units.gridUnit * 33 ? Qt.Horizontal : Qt.Vertical
        onRatioEdited: function(value) { root.companionRatio = 1 - value }

        PaneSplitter {
            id: documentPanes
            primary: sourceColumn
            ratio: root.splitRatio
            orientation: width >= Math.max(Kirigami.Units.gridUnit * 32, root.noteFontSize * 54) ? Qt.Horizontal : Qt.Vertical
            onRatioEdited: function(value) { root.splitRatio = value }
            Controls.SplitView.fillWidth: !companion.visible
            Controls.SplitView.fillHeight: !companion.visible
            Controls.SplitView.minimumWidth: Kirigami.Units.gridUnit * 6
            Controls.SplitView.minimumHeight: Kirigami.Units.gridUnit * 2

            ColumnLayout {
                id: sourceColumn
                spacing: 0
                visible: root.mode !== 0
                Controls.SplitView.minimumWidth: Kirigami.Units.gridUnit * 6
                Controls.SplitView.minimumHeight: Kirigami.Units.gridUnit * 2
                Controls.SplitView.fillWidth: root.mode === 1
                Controls.SplitView.fillHeight: root.mode === 1
                PaneHeading { visible: root.mode === 2; text: qsTr("Markdown") }
                MarkdownSourceEditor {
                    id: markdownSource
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    onSelectedTextChanged: if (selectedText.length) root.selectionPane = markdownSource
                    note: root.note
                    editorName: "markdownEditor"
                    prompt: qsTr("Markdown source")
                    wrapText: root.wrapText
                    documentSize: root.monoFontSize
                    inset: root.inset
                }
            }

            ColumnLayout {
                spacing: 0
                visible: root.mode !== 1
                Controls.SplitView.minimumWidth: Kirigami.Units.gridUnit * 6
                Controls.SplitView.minimumHeight: Kirigami.Units.gridUnit * 2
                Controls.SplitView.fillWidth: root.mode !== 1
                Controls.SplitView.fillHeight: root.mode !== 1

                PaneHeading { visible: root.mode === 2; text: qsTr("Preview") }
                MarkdownPreview {
                    id: preview
                    onSelectedTextChanged: if (selectedText.length) root.selectionPane = preview
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: !root.empty
                    note: root.note
                    documentSize: root.noteFontSize
                    inset: root.inset
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: root.empty
                    Kirigami.PlaceholderMessage {
                        objectName: "emptyNotePrompt"
                        anchors.centerIn: parent
                        width: parent.width - root.inset * 2
                        visible: root.mode === 0
                        text: qsTr("No checklist yet")
                        helpfulAction: Kirigami.Action {
                            icon.name: "document-edit"
                            text: qsTr("Write a note")
                            onTriggered: root.selectMode(1)
                        }
                    }
                }
            }
        }

        ColumnLayout {
            id: companion
            visible: root.companionVisible && !!root.additional
            property string selectedText: companionEditor.item ? companionEditor.item.selectedText : ""
            onSelectedTextChanged: if (selectedText.length) root.selectionPane = companion
            spacing: 0
            Controls.SplitView.minimumWidth: Kirigami.Units.gridUnit * 6
            Controls.SplitView.minimumHeight: Kirigami.Units.gridUnit * 2
            Controls.SplitView.fillWidth: true
            Controls.SplitView.fillHeight: true

            PaneHeading { text: qsTr("Companion notes") }
            Loader {
                id: companionEditor
                Layout.fillWidth: true
                Layout.fillHeight: true
                active: !!root.additional
                sourceComponent: MarkdownSourceEditor {
                    note: root.additional
                    editorName: "additionalEditor"
                    prompt: qsTr("Companion Markdown")
                    wrapText: root.wrapCompanion
                    documentSize: root.monoFontSize
                    inset: root.inset
                }
            }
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
        note: root.note
        additional: root.additional
    }
}
