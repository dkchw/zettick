import QtQuick
import QtQuick.Controls as Controls
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Controls.Pane {
    id: banner
    required property QtObject note
    property QtObject additional
    property string legacyDraft
    readonly property QtObject affected: note.status.length ? note
        : additional && additional.status.length ? additional : null
    visible: !!affected || legacyDraft.length > 0
    function openComparison() {
        disk.text = affected.diskSource()
        local.text = affected.source
        comparison.open()
    }
    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing
        Controls.Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: banner.affected ? banner.affected.status
                : qsTr("An older unassigned recovery draft was preserved at %1. Open it in a text editor to recover its contents.").arg(banner.legacyDraft)
        }
        Flow {
            Layout.fillWidth: true
            visible: !!banner.affected && banner.affected.conflict
            spacing: Kirigami.Units.smallSpacing

            Controls.Button {
                text: qsTr("Compare")
                onClicked: banner.openComparison()
            }
            Controls.Button {
                text: qsTr("Save recovered copy and reload")
                onClicked: banner.affected.recoverCopy()
            }
        }
    }

    Controls.Dialog {
        id: comparison
        parent: Controls.Overlay.overlay
        anchors.centerIn: parent
        width: Math.min(parent.width - 16, Kirigami.Units.gridUnit * 34)
        height: Math.min(parent.height - 16, Kirigami.Units.gridUnit * 28)
        title: qsTr("Compare Markdown versions")
        modal: true
        standardButtons: Controls.Dialog.Close

        contentItem: ColumnLayout {
            Controls.Label { text: qsTr("On disk") }
            Controls.ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: availableWidth
                Controls.TextArea {
                    id: disk
                    readOnly: true
                    selectByMouse: true
                    wrapMode: TextEdit.Wrap
                    textFormat: TextEdit.PlainText
                    Accessible.name: qsTr("On-disk Markdown")
                }
            }
            Controls.Label { text: qsTr("Local edits") }
            Controls.ScrollView {
                Layout.fillWidth: true
                Layout.fillHeight: true
                contentWidth: availableWidth
                Controls.TextArea {
                    id: local
                    readOnly: true
                    selectByMouse: true
                    wrapMode: TextEdit.Wrap
                    textFormat: TextEdit.PlainText
                    Accessible.name: qsTr("Local Markdown")
                }
            }
        }
    }
}
