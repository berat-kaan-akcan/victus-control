import QtQuick
import QtQuick.Controls.Basic as C
import VictusKontrol

C.ToolTip {
    id: root
    delay: 0
    padding: 8
    contentItem: Txt { text: root.text; size: Theme.small }
    background: Rectangle { color: Theme.raised; radius: 6; border.color: Theme.line }
}
