import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ToolBar {
    id: bar
    required property int mode
    required property bool pdfActive
    required property int pdfTab
    required property bool canCopy
    required property bool hasSelection
    signal selectMode(int mode)
    signal selectPdfTab(int tab)
    signal pdfDropped(url file)
    signal openHistory()
    property bool hasPdfTools: false
    signal openAbout()
    signal openSettings()
    signal copySource()
    signal copySelection()
    readonly property var modes: [qsTr("Auto"), qsTr("Read"), qsTr("Edit")]
    readonly property var pdfViews: [qsTr("Outline"), qsTr("Split PDF")]
    FontMetrics { id: metrics; font: bar.font }
    readonly property real sidePairWidth: Math.max(leftActions.implicitWidth, rightActions.implicitWidth)
    readonly property real labelWidth: Math.ceil(Math.max(
        metrics.advanceWidth(qsTr("PDF")),
        ...modes.map(label => metrics.advanceWidth(label)),
        ...pdfViews.map(label => metrics.advanceWidth(label))))
    readonly property real desiredCenterWidth: labelWidth + Kirigami.Units.iconSizes.small
        + Kirigami.Units.largeSpacing * 2
    readonly property real maxEachCenterWidth: Math.max(24,
        Math.floor((availableWidth - 2 * sidePairWidth - Kirigami.Units.smallSpacing) / 2))
    readonly property real centerButtonWidth: Math.min(desiredCenterWidth, maxEachCenterWidth)
    readonly property real centerButtonHeight: Math.max(Kirigami.Units.gridUnit * 1.9,
        Math.min(availableWidth * 0.09, Kirigami.Units.gridUnit * 2.2))
    implicitHeight: Math.max(centerButtonHeight + Kirigami.Units.smallSpacing, commands.implicitHeight)
    padding: 0
    horizontalPadding: Kirigami.Units.smallSpacing

    component Command: Controls.ToolButton {
        display: Controls.AbstractButton.IconOnly
        leftPadding: Kirigami.Units.smallSpacing
        rightPadding: Kirigami.Units.smallSpacing
        icon.width: Kirigami.Units.iconSizes.smallMedium
        icon.height: Kirigami.Units.iconSizes.smallMedium
        icon.color: palette.buttonText
        Accessible.name: text
        Controls.ToolTip.visible: hovered
        Controls.ToolTip.text: text
    }

    component CenterDropdown: Controls.ToolButton {
        required property bool selected
        Layout.preferredWidth: bar.centerButtonWidth
        Layout.preferredHeight: bar.centerButtonHeight
        Layout.minimumWidth: bar.centerButtonWidth
        Layout.maximumWidth: bar.centerButtonWidth
        implicitWidth: bar.centerButtonWidth
        implicitHeight: bar.centerButtonHeight
        leftPadding: Kirigami.Units.smallSpacing
        rightPadding: Kirigami.Units.smallSpacing
        icon.name: "arrow-down"
        icon.width: Kirigami.Units.iconSizes.small
        icon.height: Kirigami.Units.iconSizes.small
        LayoutMirroring.enabled: true
        display: Controls.AbstractButton.TextBesideIcon
        flat: false
        checked: selected
        Controls.ToolTip.visible: hovered
    }

    contentItem: RowLayout {
        id: commands
        spacing: 0
        RowLayout {
            id: leftActions
            spacing: 0
            Layout.preferredWidth: bar.sidePairWidth
            Layout.minimumWidth: implicitWidth
            Command {
                id: settingsButton
                objectName: "settingsButton"
                icon.name: "applications-system-symbolic"
                text: qsTr("Settings")
                onClicked: bar.openSettings()
            }
            Command {
                id: historyButton
                objectName: "historyButton"
                icon.name: "document-open-recent"
                text: qsTr("Notes & history")
                onClicked: bar.openHistory()
            }
            Item { Layout.fillWidth: true }
        }
        Item { Layout.fillWidth: true }
        RowLayout {
            id: centerActions
            spacing: Kirigami.Units.smallSpacing
            CenterDropdown {
                id: modeButton
                objectName: "modeSelector"
                selected: !bar.pdfActive
                text: bar.modes[bar.mode]
                Accessible.name: qsTr("Document mode, %1").arg(text)
                Controls.ToolTip.text: qsTr("Switch document mode")
                onClicked: modeMenu.open()
                Controls.Menu {
                    id: modeMenu
                    objectName: "modeChoices"
                    y: modeButton.height
                    Repeater {
                        model: bar.modes
                        Controls.MenuItem {
                            required property int index
                            required property string modelData
                            text: modelData
                            checkable: true
                            checked: !bar.pdfActive && bar.mode === index
                            onTriggered: bar.selectMode(index)
                        }
                    }
                }
            }
            CenterDropdown {
                id: pdfButton
                objectName: "pdfSelector"
                selected: bar.pdfActive
                enabled: bar.hasPdfTools
                text: bar.pdfActive ? bar.pdfViews[bar.pdfTab] : qsTr("PDF")
                Accessible.name: bar.pdfActive
                    ? qsTr("PDF tools, %1").arg(text) : qsTr("PDF tools")
                Controls.ToolTip.text: qsTr("Open PDF Outline or Split PDF (or drop a PDF here)")
                onClicked: pdfMenu.open()
                PdfDropArea {
                    anchors.fill: parent
                    enabled: bar.hasPdfTools
                    onPdfDropped: function(url) { bar.pdfDropped(url) }
                }
                Controls.Menu {
                    id: pdfMenu
                    objectName: "pdfChoices"
                    y: pdfButton.height
                    Controls.MenuItem {
                        objectName: "pdfOutlineAction"
                        text: bar.pdfViews[0]
                        checkable: true
                        checked: bar.pdfActive && bar.pdfTab === 0
                        onTriggered: bar.selectPdfTab(0)
                    }
                    Controls.MenuItem {
                        objectName: "pdfSplitAction"
                        text: bar.pdfViews[1]
                        checkable: true
                        checked: bar.pdfActive && bar.pdfTab === 1
                        onTriggered: bar.selectPdfTab(1)
                    }
                }
            }
        }
        Item { Layout.fillWidth: true }
        RowLayout {
            id: rightActions
            spacing: 0
            Layout.preferredWidth: bar.sidePairWidth
            Layout.minimumWidth: implicitWidth
            Item { Layout.fillWidth: true }
            Command {
                id: overflowButton
                objectName: "overflowButton"
                icon.name: "overflow-menu"
                text: qsTr("More actions")
                onClicked: overflow.open()
                Controls.Menu {
                    id: overflow
                    objectName: "overflowMenu"
                    y: parent.height
                    Controls.MenuItem { objectName: "aboutAction"; text: qsTr("About Zettick…"); onTriggered: bar.openAbout() }
                }
            }
            Command {
                id: copyButton
                icon.name: "edit-paste"
                text: qsTr("Copy")
                enabled: !bar.pdfActive && (bar.canCopy || bar.hasSelection)
                onClicked: copyMenu.open()
                Controls.Menu {
                    id: copyMenu
                    y: parent.height
                    Controls.MenuItem {
                        text: qsTr("Original Markdown")
                        enabled: bar.canCopy
                        onTriggered: bar.copySource()
                    }
                    Controls.MenuItem {
                        text: qsTr("Selected text")
                        enabled: bar.hasSelection
                        onTriggered: bar.copySelection()
                    }
                }
            }
        }
    }
}
