import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Layouts
import VictusKontrol

// A list of unknown length: scrolls by itself once it is taller than maxHeight, so the page does not have to.
C.ScrollView {
    id: root
    property real maxHeight: Infinity
    default property alias content: column.data
    readonly property bool overflows: column.implicitHeight > maxHeight

    Layout.fillWidth: true
    Layout.preferredHeight: Math.min(column.implicitHeight, maxHeight)
    visible: column.implicitHeight > 0
    clip: true
    palette.mid: Theme.line // the bar
contentWidth: availableWidth
    contentHeight: column.implicitHeight
    C.ScrollBar.horizontal.policy: C.ScrollBar.AlwaysOff
    C.ScrollBar.vertical.policy: overflows ? C.ScrollBar.AlwaysOn : C.ScrollBar.AlwaysOff

    ColumnLayout {
        id: column
        width: root.availableWidth - (root.overflows ? 16 : 0)
        spacing: 14
    }
}
