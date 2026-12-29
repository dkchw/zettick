import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ToolBar {
    id: bar
    required property int mode
    required property bool canCopy
    required property bool hasSelection
    required property bool hasUnfinished
    signal selectMode(int mode)
    signal openHistory()
    property bool hasPdfTools: false
    signal openPdfTools()
    signal openAbout()
    signal openSettings()
    signal copySource()
    signal copySelection()
    signal copyUnfinished()
    readonly property var modes: [qsTr("Auto"), qsTr("Read"), qsTr("Edit")]
    readonly property real modeHeight: Math.max(Kirigami.Units.gridUnit * 2,
        Math.min(availableWidth * 0.10, Kirigami.Units.gridUnit * 2.5))
    implicitHeight: Math.max(modeHeight, commands.implicitHeight)
    padding: 0
    horizontalPadding: Kirigami.Units.smallSpacing

    component Command: Controls.ToolButton {
        display: Controls.AbstractButton.IconOnly
        icon.width: Kirigami.Units.iconSizes.smallMedium
        icon.height: Kirigami.Units.iconSizes.smallMedium
        icon.color: palette.buttonText
        Accessible.name: text
        Controls.ToolTip.visible: hovered
        Controls.ToolTip.text: text
    }

    contentItem: RowLayout {
        id: commands
        spacing: 0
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
            text: qsTr("Note history")
            onClicked: bar.openHistory()
        }
        Item { Layout.fillWidth: true }
        Controls.ToolButton {
            id: modeButton
            objectName: "modeSelector"
            text: bar.modes[bar.mode]
            icon.name: "arrow-down"
            icon.width: Kirigami.Units.iconSizes.small
            icon.height: Kirigami.Units.iconSizes.small
            LayoutMirroring.enabled: true
            display: Controls.AbstractButton.TextBesideIcon
            Accessible.name: qsTr("Document mode, %1").arg(text)
            Controls.ToolTip.visible: hovered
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
                        checked: bar.mode === index
                        onTriggered: bar.selectMode(index)
                    }
                }
            }
        }
        Item { Layout.fillWidth: true }
        Command {
            id: pdfToolsButton
            objectName: "pdfToolsButton"
            icon.name: "application-pdf"
            text: qsTr("Split PDF")
            enabled: bar.hasPdfTools
            onClicked: bar.openPdfTools()
        }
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
            enabled: bar.canCopy || bar.hasSelection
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
                Controls.MenuItem {
                    text: qsTr("Unfinished tasks")
                    enabled: bar.hasUnfinished
                    onTriggered: bar.copyUnfinished()
                }
            }
        }
    }
}
