import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.ApplicationWindow {
    id: dialog
    objectName: "preferences"
    required property Window ownerWindow
    required property QtObject settings
    readonly property bool writable: !!settings && !settings.managed
    title: qsTr("Settings")
    transientParent: ownerWindow
    flags: Qt.Dialog
    modality: Qt.WindowModal
    visible: false
    font: ownerWindow.font
    palette: ownerWindow.palette
    color: palette.window
    minimumWidth: Math.min(screen.desktopAvailableWidth, Kirigami.Units.gridUnit * 16)
    minimumHeight: Math.min(screen.desktopAvailableHeight, Kirigami.Units.gridUnit * 10)
    width: Math.min(screen.desktopAvailableWidth, Math.max(360, Kirigami.Units.gridUnit * 21))
    height: Math.min(screen.desktopAvailableHeight, Math.max(370, Kirigami.Units.gridUnit * 22))

    Connections {
        target: dialog.ownerWindow
        function onVisibleChanged() { if (!dialog.ownerWindow.visible) dialog.hide() }
    }
    Shortcut { sequence: "Escape"; onActivated: dialog.close() }

    function openSettings() {
        if (!settings)
            return
        storagePath.text = settings.directory
        noteSize.value = settings.noteSize
        interfaceSize.value = settings.interfaceSize
        monoSize.value = settings.monoSize
        wrapTextOption.checked = settings.wrapText
        wrapCompanion.checked = settings.wrapCompanion
        trayEnabled.checked = settings.trayEnabled
        startup.currentIndex = ["tray", "restore", "show"].indexOf(settings.startupAction)
        closeAction.currentIndex = ["tray", "quit", "ask"].indexOf(settings.closeAction)
        minimizeAction.currentIndex = settings.minimizeAction === "tray" ? 1 : 0
        trayAction.currentIndex = settings.primaryAction === "show" ? 1 : 0
        feedback.text = ""
        show()
        requestActivate()
    }

    component SizeControl: Controls.SpinBox {
        from: 0
        to: 40
        editable: true
        enabled: dialog.writable
        textFromValue: function(value) { return value ? qsTr("%1 pt").arg(value) : qsTr("Default") }
        valueFromText: function(text) { return parseInt(text) || 0 }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Kirigami.Units.largeSpacing * 2
        spacing: Kirigami.Units.largeSpacing
        Controls.ComboBox {
            id: section
            Layout.fillWidth: true
            model: [qsTr("Appearance"), qsTr("Window and tray"), qsTr("Storage")]
            Accessible.name: qsTr("Settings section")
            onCurrentIndexChanged: {
                feedback.text = ""
                scroller.contentItem.contentY = 0
            }
        }
        Controls.ScrollView {
            id: scroller
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 0
            implicitHeight: fields.implicitHeight
            contentWidth: availableWidth
            clip: true
            ColumnLayout {
                id: fields
                width: scroller.availableWidth
                spacing: Kirigami.Units.largeSpacing
                Controls.Label {
                    visible: !!dialog.settings && !!dialog.settings.managed
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                    text: qsTr("Managed by Home Manager")
                }
                GridLayout {
                    visible: section.currentIndex === 0
                    Layout.fillWidth: true
                    columns: scroller.availableWidth >= Kirigami.Units.gridUnit * 14 ? 2 : 1
                    columnSpacing: Kirigami.Units.largeSpacing
                    rowSpacing: Kirigami.Units.smallSpacing
                    Controls.Label { text: qsTr("Document text"); Layout.fillWidth: true }
                    SizeControl { id: noteSize; Accessible.name: qsTr("Document text size") }
                    Controls.Label { text: qsTr("Source text"); Layout.fillWidth: true }
                    SizeControl { id: monoSize; Accessible.name: qsTr("Source text size") }
                    Controls.Label { text: qsTr("Interface text"); Layout.fillWidth: true }
                    SizeControl { id: interfaceSize; to: 24; Accessible.name: qsTr("Interface text size") }
                }
                ColumnLayout {
                    visible: section.currentIndex === 0
                    Layout.fillWidth: true
                    enabled: dialog.writable
                    Controls.CheckBox { id: wrapTextOption; text: qsTr("Wrap Markdown source") }
                    Controls.CheckBox { id: wrapCompanion; text: qsTr("Wrap companion notes") }
                    Controls.Button {
                        text: qsTr("Apply appearance")
                        onClicked: feedback.text = dialog.settings.saveAppearance(noteSize.value,
                            interfaceSize.value, monoSize.value, wrapTextOption.checked, wrapCompanion.checked)
                    }
                }
                ColumnLayout {
                    visible: section.currentIndex === 1
                    Layout.fillWidth: true
                    Controls.CheckBox { id: trayEnabled; text: qsTr("Enable system tray"); enabled: dialog.writable }
                    Controls.CheckBox {
                        text: qsTr("Start at login")
                        enabled: !!dialog.settings && !dialog.settings.autostartManaged
                        checked: !!dialog.settings && !!dialog.settings.autostart
                        onClicked: {
                            feedback.text = dialog.settings.setAutostart(checked)
                            checked = Qt.binding(() => dialog.settings.autostart)
                        }
                    }
                    Controls.Label { text: qsTr("At login") }
                    Controls.ComboBox {
                        id: startup
                        Layout.fillWidth: true
                        model: [qsTr("Silent tray"), qsTr("Restore visibility"), qsTr("Show note")]
                        enabled: dialog.writable && trayEnabled.checked
                        Accessible.name: qsTr("Login behavior")
                    }
                    Controls.Label { text: qsTr("On close") }
                    Controls.ComboBox {
                        id: closeAction
                        Layout.fillWidth: true
                        model: [qsTr("Hide to tray"), qsTr("Quit"), qsTr("Ask")]
                        enabled: dialog.writable
                        Accessible.name: qsTr("When the window closes")
                    }
                    Controls.Label { text: qsTr("On minimize") }
                    Controls.ComboBox {
                        id: minimizeAction
                        Layout.fillWidth: true
                        model: [qsTr("Minimize normally"), qsTr("Hide to tray")]
                        enabled: dialog.writable && trayEnabled.checked
                        Accessible.name: qsTr("When minimizing")
                    }
                    Controls.Label { text: qsTr("Tray icon click") }
                    Controls.ComboBox {
                        id: trayAction
                        Layout.fillWidth: true
                        model: [qsTr("Toggle note"), qsTr("Show note")]
                        enabled: dialog.writable && trayEnabled.checked
                        Accessible.name: qsTr("Tray icon click")
                    }
                    Controls.Button {
                        text: qsTr("Apply behavior")
                        enabled: dialog.writable
                        onClicked: feedback.text = dialog.settings.saveLifecycle(trayEnabled.checked,
                            ["tray", "restore", "show"][startup.currentIndex], ["tray", "quit", "ask"][closeAction.currentIndex],
                            ["normal", "tray"][minimizeAction.currentIndex], ["toggle", "show"][trayAction.currentIndex])
                    }
                }
                ColumnLayout {
                    visible: section.currentIndex === 2
                    Layout.fillWidth: true
                    Controls.Label { text: qsTr("Note storage folder") }
                    Controls.TextField {
                        id: storagePath
                        Layout.fillWidth: true
                        readOnly: !dialog.writable
                        selectByMouse: true
                        Accessible.name: qsTr("Note storage folder")
                    }
                    Controls.Button {
                        text: qsTr("Save location")
                        enabled: dialog.writable
                        onClicked: feedback.text = dialog.settings.saveDirectory(storagePath.text)
                    }
                }
                Controls.Label {
                    id: feedback
                    visible: text.length > 0
                    Layout.fillWidth: true
                    wrapMode: Text.Wrap
                }
            }
        }
    }

    footer: Controls.DialogButtonBox {
        standardButtons: Controls.DialogButtonBox.Close
        onRejected: dialog.close()
    }
}
