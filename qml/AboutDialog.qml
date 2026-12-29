import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ApplicationWindow {
    id: dialog
    objectName: "aboutDialog"
    required property Window ownerWindow
    title: qsTr("About Zettick")
    transientParent: ownerWindow
    flags: Qt.Dialog
    modality: Qt.WindowModal
    visible: false
    font: ownerWindow.font
    palette: ownerWindow.palette
    color: palette.window
    minimumWidth: Math.min(screen.desktopAvailableWidth, Kirigami.Units.gridUnit * 16)
    minimumHeight: Math.min(screen.desktopAvailableHeight, Kirigami.Units.gridUnit * 10)
    width: Math.min(screen.desktopAvailableWidth, Math.max(320, Kirigami.Units.gridUnit * 18))
    height: Math.min(screen.desktopAvailableHeight,
        Math.max(240, content.implicitHeight + Kirigami.Units.largeSpacing * 4 + buttonBox.implicitHeight))

    Connections {
        target: dialog.ownerWindow
        function onVisibleChanged() { if (!dialog.ownerWindow.visible) dialog.hide() }
    }
    Shortcut { sequence: "Escape"; onActivated: dialog.close() }

    function openAbout() {
        show()
        requestActivate()
    }

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing * 2
        spacing: Kirigami.Units.largeSpacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.largeSpacing
            Kirigami.Icon {
                source: "org.zettick.Zettick"
                fallback: "view-list-details"
                implicitWidth: Kirigami.Units.iconSizes.huge
                implicitHeight: Kirigami.Units.iconSizes.huge
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: Kirigami.Units.smallSpacing / 2
                Kirigami.Heading {
                    Layout.fillWidth: true
                    level: 2
                    textFormat: Text.PlainText
                    text: qsTr("Zettick")
                }
                Controls.Label {
                    objectName: "aboutVersion"
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: qsTr("Version %1").arg(Qt.application.version)
                }
            }
        }

        Controls.Label {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            text: qsTr("Local Markdown sticky notes and PDF tools for KDE Plasma.")
        }

        Controls.Label {
            Layout.fillWidth: true
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            opacity: 0.75
            text: qsTr("License: GPL-3.0-or-later")
        }

        Item { Layout.fillHeight: true }
    }

    footer: Controls.DialogButtonBox {
        id: buttonBox
        standardButtons: Controls.DialogButtonBox.Close
        onRejected: dialog.close()
    }
}
