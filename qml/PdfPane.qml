import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
    id: pane
    objectName: "pdfPane"
    required property QtObject tools
    property int currentTab: 1
    readonly property bool ready: !!tools && tools.pages > 0 && !tools.busy
    readonly property bool individual: scope.currentIndex === 0
    readonly property bool useSourceFolder: outputMode.currentIndex === 0
    property url outputFolder: tools ? tools.desktop : ""
    property list<int> selectedSections: []
    readonly property int maxLevel: !individual && method.currentIndex === 2
        ? Math.max(0, level.currentIndex) : 0
    property int revision: 0
    readonly property var splitPlan: {
        // The new PDF can have the same name and page count as the previous one.
        const document = revision
        return tools && currentTab === 1
            ? tools.plan(method.currentIndex, cuts.text, individual, maxLevel) : {ranges: [], error: ""}
    }
    readonly property string outline: {
        const document = revision
        return tools && currentTab === 0 ? tools.markdown(numbers.checked) : ""
    }
    readonly property string targetPath: {
        const document = revision
        if (!tools)
            return ""
        if (useSourceFolder)
            return tools.pages > 0 ? tools.sectionFolderPath() : qsTr("New folder next to original PDF")
        return tools.folderPath(outputFolder)
    }

    Connections {
        target: pane.tools
        function onLoaded() {
            cuts.clear()
            pane.revision++
            pane.selectedSections = []
            level.currentIndex = 0
        }
    }

    Dialogs.FileDialog {
        id: filePicker
        title: qsTr("Open PDF")
        nameFilters: [qsTr("PDF documents (*.pdf *.PDF)"), qsTr("All files (*)")]
        onAccepted: pane.tools.load(selectedFile)
    }
    Dialogs.FolderDialog {
        id: folderPicker
        title: qsTr("Choose export folder")
        onAccepted: pane.outputFolder = selectedFolder
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing
        spacing: Kirigami.Units.largeSpacing
        RowLayout {
            Layout.fillWidth: true
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Kirigami.Heading {
                    Layout.fillWidth: true
                    level: 3
                    textFormat: Text.PlainText
                    text: pane.tools && pane.tools.fileName || qsTr("Drop a PDF here")
                    elide: Text.ElideMiddle
                }
                Controls.Label {
                    visible: !!pane.tools && pane.tools.pages > 0
                    text: pane.tools ? qsTr("Pages: %1").arg(pane.tools.pages) : ""
                }
            }
            Controls.Button {
                objectName: "clearPdf"
                text: qsTr("Clear")
                icon.name: "edit-clear"
                enabled: !!pane.tools && !pane.tools.busy
                    && (pane.tools.pages > 0 || pane.tools.message.length > 0)
                Accessible.name: qsTr("Clear PDF")
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: qsTr("Clear current PDF and reset controls")
                onClicked: pane.tools.clear()
            }
            Controls.Button {
                text: qsTr("Open PDF…")
                icon.name: "document-open"
                enabled: !!pane.tools && !pane.tools.busy
                onClicked: filePicker.open()
            }
        }
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: pane.currentTab
            ColumnLayout {
                RowLayout {
                    Layout.fillWidth: true
                    Controls.CheckBox {
                        id: numbers
                        objectName: "outlineNumbers"
                        text: qsTr("Include page numbers")
                        enabled: pane.outline.length > 0
                    }
                    Item { Layout.fillWidth: true }
                    Controls.ToolButton {
                        objectName: "copyOutline"
                        text: qsTr("Copy Markdown")
                        icon.name: "edit-copy"
                        Accessible.name: text
                        display: Controls.AbstractButton.IconOnly
                        Controls.ToolTip.visible: hovered
                        Controls.ToolTip.text: text
                        enabled: pane.outline.length > 0
                        onClicked: pane.tools.copyOutline(numbers.checked)
                    }
                }
                Controls.ScrollView {
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    Controls.TextArea {
                        objectName: "outlineMarkdown"
                        text: pane.outline
                        readOnly: true
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        Accessible.name: qsTr("Markdown outline")
                        placeholderText: pane.ready ? qsTr("This PDF has no bookmarks.")
                            : qsTr("Open or drop a PDF to see its bookmarks as Markdown.")
                    }
                }
            }
            Controls.ScrollView {
                id: splitScroll
                clip: true
                contentWidth: availableWidth
                ColumnLayout {
                    width: splitScroll.availableWidth
                    spacing: Kirigami.Units.smallSpacing
                    enabled: pane.ready
                    Controls.Label { text: qsTr("Export mode") }
                    Controls.ComboBox {
                        id: scope
                        objectName: "pdfScope"
                        Layout.fillWidth: true
                        Accessible.name: qsTr("Export mode")
                        model: [qsTr("Individual sections"), qsTr("Entire file")]
                    }
                    Controls.Label { text: qsTr("Cut method"); Layout.topMargin: Kirigami.Units.smallSpacing }
                    Controls.ComboBox {
                        id: method
                        objectName: "pdfMethod"
                        Layout.fillWidth: true
                        Accessible.name: qsTr("Cut method")
                        onCurrentIndexChanged: pane.selectedSections = []
                        currentIndex: 2
                        model: [qsTr("Last page of the first file"), qsTr("First page of the second file"), qsTr("PDF bookmarks")]
                    }
                    Controls.Label {
                        visible: level.visible
                        Layout.topMargin: Kirigami.Units.smallSpacing
                        text: qsTr("Split at bookmark level")
                    }
                    Controls.ComboBox {
                        id: level
                        objectName: "pdfLevel"
                        Layout.fillWidth: true
                        visible: !pane.individual && method.currentIndex === 2 && count > 1
                        Accessible.name: qsTr("Split at bookmark level")
                        model: pane.tools ? pane.tools.bookmarkLevels : []
                    }
                    Controls.Label { visible: cuts.visible; text: qsTr("Cut pages") }
                    Controls.TextField {
                        id: cuts
                        objectName: "pdfCuts"
                        Layout.fillWidth: true
                        visible: method.currentIndex !== 2
                        Accessible.name: qsTr("Cut pages, separated by commas")
                        placeholderText: qsTr("e.g. 5, 12")
                        onTextChanged: pane.selectedSections = []
                    }
                    Controls.Label {
                        Layout.fillWidth: true
                        visible: pane.splitPlan.error.length > 0
                        text: pane.splitPlan.error
                        wrapMode: Text.Wrap
                    }
                    Controls.Label {
                        visible: rangeList.visible
                        Layout.topMargin: Kirigami.Units.smallSpacing
                        text: qsTr("Sections to export")
                    }
                    Controls.ScrollView {
                        id: rangeList
                        Layout.fillWidth: true
                        Layout.preferredHeight: Math.min(Kirigami.Units.gridUnit * 9, list.contentHeight)
                        visible: list.count > 0
                        ListView {
                            id: list
                            objectName: "pdfRanges"
                            clip: true
                            model: pane.splitPlan.ranges
                            delegate: pane.individual ? checkableRange : previewRange
                            Component {
                                id: checkableRange
                                Controls.CheckDelegate {
                                    required property int index
                                    required property var modelData
                                    width: ListView.view.width
                                    text: modelData.label
                                    Accessible.name: text
                                    checked: pane.selectedSections.includes(index)
                                    onToggled: {
                                        const selection = pane.selectedSections
                                        pane.selectedSections = checked ? selection.concat(index)
                                            : selection.filter(i => i !== index)
                                    }
                                }
                            }
                            Component {
                                id: previewRange
                                Controls.Label {
                                    required property var modelData
                                    width: ListView.view.width
                                    padding: Kirigami.Units.smallSpacing
                                    text: modelData.label
                                    textFormat: Text.PlainText
                                    wrapMode: Text.Wrap
                                }
                            }
                        }
                    }
                    Controls.Label { text: qsTr("Output location"); Layout.topMargin: Kirigami.Units.smallSpacing }
                    Controls.ComboBox {
                        id: outputMode
                        objectName: "pdfOutputMode"
                        Layout.fillWidth: true
                        Accessible.name: qsTr("Output location")
                        model: [qsTr("New folder next to original PDF"), qsTr("Choose folder…")]
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Controls.Label {
                            objectName: "pdfOutputPath"
                            Layout.fillWidth: true
                            text: pane.targetPath
                            textFormat: Text.PlainText
                            elide: Text.ElideMiddle
                        }
                        Controls.Button {
                            objectName: "changePdfFolder"
                            visible: !pane.useSourceFolder
                            text: qsTr("Change…")
                            onClicked: {
                                folderPicker.currentFolder = pane.outputFolder
                                folderPicker.open()
                            }
                        }
                    }
                    Controls.Button {
                        objectName: "exportPdf"
                        Layout.alignment: Qt.AlignRight
                        Layout.topMargin: Kirigami.Units.smallSpacing
                        text: !pane.individual ? qsTr("Export all sections")
                            : pane.selectedSections.length === 1 ? qsTr("Export section")
                            : pane.selectedSections.length > 1 ? qsTr("Export %1 sections").arg(pane.selectedSections.length)
                            : qsTr("Export selected sections")
                        icon.name: "document-save"
                        enabled: pane.ready && pane.splitPlan.ranges.length > 0
                            && (!pane.individual || pane.selectedSections.length > 0)
                        onClicked: pane.tools.exportPdf(
                            pane.useSourceFolder ? pane.tools.sourceFolder : pane.outputFolder,
                            method.currentIndex, cuts.text, pane.individual, pane.selectedSections,
                            pane.maxLevel, pane.useSourceFolder)
                    }
                }
            }
        }
        Controls.Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: pane.tools ? pane.tools.message : ""
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
        }
    }
}
