import QtQuick
import QtQuick.Templates as T
import VictusKontrol

T.AbstractButton {
    id: root
    property bool strong: false // the main action of a page
    implicitWidth: label.implicitWidth + 28
    implicitHeight: 34
    hoverEnabled: true
    opacity: enabled ? 1 : 0.5
    background: Rectangle {
        radius: 9
        color: root.strong ? (root.hovered ? Qt.lighter(Theme.accent, 1.08) : Theme.accent) : root.pressed ? Theme.line : root.hovered ? Theme.raised : Qt.alpha(Theme.raised, 0.6)
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.text
    }
    contentItem: Txt {
        id: label
        text: root.text
        color: root.strong ? Theme.ink : Theme.text
        font.weight: root.strong ? Font.DemiBold : Font.Normal
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
    }
}
