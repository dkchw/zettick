import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ApplicationWindow {
    id: window
    required property QtObject tools
    readonly property bool ready: !!tools && tools.pages > 0 && !tools.busy
    readonly property bool individual: scope.currentIndex === 0
    property url outputFolder: tools ? tools.desktop : ""
    property list<int> selectedSections: []
    readonly property int maxLevel: !individual && method.currentIndex === 2
        ? Math.max(0, level.currentIndex) : 0
    property int revision: 0
    readonly property var splitPlan: {
        // The new PDF can have the same name and page count as the previous one.
        const document = revision
        return tools && tabs.currentIndex === 1
            ? tools.plan(method.currentIndex, cuts.text, individual, maxLevel) : {ranges: [], error: ""}
    }
    readonly property string outline: {
        const document = revision
        return tools && tabs.currentIndex === 0 ? tools.markdown(numbers.checked) : ""
    }
    title: qsTr("PDF tools — Zettick")
    visible: false
    minimumWidth: 340
    minimumHeight: 320
    width: Math.min(640, Screen.desktopAvailableWidth || 640)
    height: Math.min(650, Screen.desktopAvailableHeight || 650)

    function present(tabIndex) {
        if (tabIndex !== undefined)
            tabs.currentIndex = tabIndex
        show()
        raise()
        requestActivate()
    }
    Connections {
        target: window.tools
        function onLoaded() {
            cuts.clear()
            window.revision++
            window.selectedSections = []
            level.currentIndex = 0
        }
    }

    Dialogs.FileDialog {
        id: filePicker
        title: qsTr("Open PDF")
        nameFilters: [qsTr("PDF documents (*.pdf *.PDF)"), qsTr("All files (*)")]
        onAccepted: window.tools.load(selectedFile)
    }
    Dialogs.FolderDialog {
        id: folderPicker
        title: qsTr("Choose export folder")
        onAccepted: window.outputFolder = selectedFolder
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
                    level: 2
                    textFormat: Text.PlainText
                    text: window.tools && window.tools.fileName || qsTr("Drop a PDF here")
                    elide: Text.ElideMiddle
                }
                Controls.Label {
                    visible: !!window.tools && window.tools.pages > 0
                    text: window.tools ? qsTr("Pages: %1").arg(window.tools.pages) : ""
                }
            }
            Controls.Button {
                objectName: "clearPdf"
                text: qsTr("Clear")
                icon.name: "edit-clear"
                visible: !!window.tools && (window.tools.pages > 0 || window.tools.message.length > 0)
                enabled: !!window.tools && !window.tools.busy
                Accessible.name: qsTr("Clear PDF")
                Controls.ToolTip.visible: hovered
                Controls.ToolTip.text: qsTr("Clear current PDF and reset controls")
                onClicked: window.tools.clear()
            }
            Controls.Button {
                text: qsTr("Open PDF…")
                icon.name: "document-open"
                enabled: !!window.tools && !window.tools.busy
                onClicked: filePicker.open()
            }
        }
        Controls.TabBar {
            id: tabs
            objectName: "pdfTabs"
            Layout.fillWidth: true
            Controls.TabButton { text: qsTr("Outline") }
            Controls.TabButton { text: qsTr("Split PDF") }
        }
        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: tabs.currentIndex
            ColumnLayout {
                RowLayout {
                    Layout.fillWidth: true
                    Controls.CheckBox {
                        id: numbers
                        objectName: "outlineNumbers"
                        text: qsTr("Include page numbers")
                        enabled: window.outline.length > 0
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
                        enabled: window.outline.length > 0
                        onClicked: window.tools.copyOutline(numbers.checked)
                    }
                }
                Controls.ScrollView {
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    Controls.TextArea {
                        objectName: "outlineMarkdown"
                        text: window.outline
                        readOnly: true
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        Accessible.name: qsTr("Markdown outline")
                        placeholderText: window.ready ? qsTr("This PDF has no bookmarks.")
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
                    enabled: window.ready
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
                        onCurrentIndexChanged: window.selectedSections = []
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
                        visible: !window.individual && method.currentIndex === 2 && count > 1
                        Accessible.name: qsTr("Split at bookmark level")
                        model: window.tools ? window.tools.bookmarkLevels : []
                    }
                    Controls.Label { visible: cuts.visible; text: qsTr("Cut pages") }
                    Controls.TextField {
                        id: cuts
                        objectName: "pdfCuts"
                        Layout.fillWidth: true
                        visible: method.currentIndex !== 2
                        Accessible.name: qsTr("Cut pages, separated by commas")
                        placeholderText: qsTr("e.g. 5, 12")
                        onTextChanged: window.selectedSections = []
                    }
                    Controls.Label {
                        Layout.fillWidth: true
                        visible: window.splitPlan.error.length > 0
                        text: window.splitPlan.error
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
                            model: window.splitPlan.ranges
                            delegate: window.individual ? checkableRange : previewRange
                            Component {
                                id: checkableRange
                                Controls.CheckDelegate {
                                    required property int index
                                    required property var modelData
                                    width: ListView.view.width
                                    text: modelData.label
                                    Accessible.name: text
                                    checked: window.selectedSections.includes(index)
                                    onToggled: {
                                        const selection = window.selectedSections
                                        window.selectedSections = checked ? selection.concat(index)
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
                    Controls.Label { text: qsTr("Output folder"); Layout.topMargin: Kirigami.Units.smallSpacing }
                    RowLayout {
                        Layout.fillWidth: true
                        Controls.Label {
                            Layout.fillWidth: true
                            text: window.tools ? window.tools.folderPath(window.outputFolder) : ""
                            textFormat: Text.PlainText
                            elide: Text.ElideMiddle
                        }
                        Controls.Button {
                            text: qsTr("Change…")
                            onClicked: {
                                folderPicker.currentFolder = window.outputFolder
                                folderPicker.open()
                            }
                        }
                    }
                    Controls.Button {
                        objectName: "exportPdf"
                        Layout.alignment: Qt.AlignRight
                        Layout.topMargin: Kirigami.Units.smallSpacing
                        text: !window.individual ? qsTr("Export all sections")
                            : window.selectedSections.length === 1 ? qsTr("Export section")
                            : window.selectedSections.length > 1 ? qsTr("Export %1 sections").arg(window.selectedSections.length)
                            : qsTr("Export selected sections")
                        icon.name: "document-save"
                        enabled: window.ready && window.splitPlan.ranges.length > 0
                            && (!window.individual || window.selectedSections.length > 0)
                        onClicked: window.tools.exportPdf(window.outputFolder, method.currentIndex,
                            cuts.text, window.individual, window.selectedSections, window.maxLevel)
                    }
                }
            }
        }
        Controls.Label {
            Layout.fillWidth: true
            visible: text.length > 0
            text: window.tools ? window.tools.message : ""
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
        }
    }

    PdfDropArea {
        anchors.fill: parent
        enabled: !!window.tools && !window.tools.busy
        onPdfDropped: function(url) { window.tools.load(url) }
    }
}
