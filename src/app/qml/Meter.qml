import QtQuick
import QtQuick.Layouts
import VictusKontrol

Rectangle {
    id: root
    property real share: 0 // 0..1
    Layout.fillWidth: true
    implicitHeight: 8
    radius: 4
    color: Theme.raised
    Rectangle {
        width: Math.max(parent.height, parent.width * Math.max(0, Math.min(1, root.share)))
        height: parent.height
        radius: 4
        color: Theme.accent
    }
}
