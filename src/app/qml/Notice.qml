import QtQuick
import QtQuick.Layouts
import VictusKontrol

RowLayout {
    id: root
    readonly property bool isNotice: true // lets the page count its height
    property string text
    property bool problem: false

    visible: text.length > 0
    spacing: 12
    Layout.fillWidth: true
    Accessible.role: Accessible.AlertMessage
    Accessible.name: text

    Rectangle {
        Layout.fillHeight: true
        implicitWidth: 3
        radius: 1.5
        color: root.problem ? Theme.warning : Theme.line
    }
    Icon { visible: root.problem; name: "warning"; color: Theme.warning }
    Txt {
        Layout.fillWidth: true
        text: root.text
        color: root.problem ? Theme.text : Theme.muted
        wrapMode: Text.WordWrap
    }
}
