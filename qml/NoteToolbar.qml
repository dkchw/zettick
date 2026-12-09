import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ToolBar {
    id: bar
    required property int mode
    required property bool hasCompanion
    required property bool companionVisible
    required property bool canCopy
    required property bool hasSelection
    required property bool hasUnfinished
    signal selectMode(int mode)
    signal toggleCompanion()
    property bool hasPdfTools: false
    signal openPdfTools()
    signal openSettings()
    signal copySource()
    signal copySelection()
    signal copyUnfinished()
    readonly property var modes: [qsTr("Read"), qsTr("Edit"), qsTr("Split")]
    FontMetrics { id: metrics; font: bar.font }
    readonly property real minimumTabWidth: Math.ceil(Math.max(...modes.map(label => metrics.advanceWidth(label))))
        + 2 * Kirigami.Units.largeSpacing
    readonly property bool wide: availableWidth >= 3 * minimumTabWidth + settingsButton.implicitWidth
        + companionButton.implicitWidth + overflowButton.implicitWidth + copyButton.implicitWidth
        + 2 * Kirigami.Units.smallSpacing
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
            id: companionButton
            objectName: "companionButton"
            icon.name: "note-symbolic"
            text: qsTr("Companion note")
            enabled: bar.hasCompanion
            checkable: true
            checked: bar.companionVisible
            onClicked: bar.toggleCompanion()
        }
        Item { visible: !bar.wide; Layout.fillWidth: true }
        Controls.TabBar {
            id: modeTabs
            objectName: "noteModes"
            visible: bar.wide
            Layout.fillWidth: true
            implicitWidth: bar.modes.length * bar.minimumTabWidth
            Layout.minimumWidth: implicitWidth
            Layout.leftMargin: Kirigami.Units.smallSpacing
            Layout.rightMargin: Kirigami.Units.smallSpacing
            currentIndex: bar.mode
            Accessible.name: qsTr("Document mode")
            Repeater {
                model: bar.modes
                Controls.TabButton {
                    required property int index
                    required property string modelData
                    text: modelData
                    width: (modeTabs.availableWidth - (bar.modes.length - 1) * modeTabs.spacing) / bar.modes.length
                    height: Math.max(implicitHeight, bar.modeHeight)
                    onClicked: bar.selectMode(index)
                }
            }
        }
        Controls.ToolButton {
            id: modeButton
            objectName: "compactModes"
            visible: !bar.wide
            text: bar.modes[bar.mode]
            icon.name: "arrow-down"
            icon.width: Kirigami.Units.iconSizes.small
            icon.height: Kirigami.Units.iconSizes.small
            LayoutMirroring.enabled: true
            display: Controls.AbstractButton.TextBesideIcon
            Accessible.name: qsTr("Document mode, %1").arg(text)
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
        Item { visible: !bar.wide; Layout.fillWidth: true }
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
                Controls.MenuItem { objectName: "pdfToolsAction"; text: qsTr("PDF tools…"); enabled: bar.hasPdfTools; onTriggered: bar.openPdfTools() }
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
