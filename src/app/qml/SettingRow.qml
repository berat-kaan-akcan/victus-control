import QtQuick
import QtQuick.Layouts
import VictusKontrol

// Label on the left, control on the right; stacks when there is no room.
GridLayout {
    id: root
    property string title
    property string detail
    // What the label needs at least beside the control.
    readonly property real labelWidth: Math.max(Math.min(180, note.implicitWidth), Math.min(150, label.implicitWidth))
    default property alias control: slot.data
    readonly property bool stacked: width < labelWidth + slot.implicitWidth + 24

    Layout.fillWidth: true
    columns: stacked ? 1 : 2
    columnSpacing: 24
    rowSpacing: 8

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2
        opacity: root.enabled ? 1 : 0.5
        Txt { id: label; Layout.fillWidth: true; text: root.title; wrapMode: Text.WordWrap }
        Txt {
            id: note
            Layout.fillWidth: true
            visible: text.length > 0
            text: root.detail
            size: Theme.small
            color: Theme.muted
            wrapMode: Text.WordWrap
        }
    }
    RowLayout {
        id: slot
        Layout.fillWidth: root.stacked // lets a wide control shrink to the row
        Layout.alignment: root.stacked ? Qt.AlignLeft : Qt.AlignRight | Qt.AlignVCenter
        Layout.maximumWidth: root.width
    }
}
