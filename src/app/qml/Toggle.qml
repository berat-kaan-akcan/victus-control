import QtQuick
import QtQuick.Templates as T
import VictusKontrol

T.Switch {
    id: root
    implicitWidth: 46
    implicitHeight: 26
    hoverEnabled: true
    opacity: enabled ? 1 : 0.5
    indicator: Rectangle {
        width: 46
        height: 26
        radius: 13
        color: root.checked ? Theme.accent : Theme.raised
        border.width: root.visualFocus ? 2 : 0
        border.color: Theme.text
        Rectangle {
            x: root.checked ? 23 : 3
            y: 3
            width: 20
            height: 20
            radius: 10
            color: root.checked ? Theme.ink : Theme.muted
            Behavior on x { NumberAnimation { duration: 120; easing.type: Easing.OutCubic } }
        }
    }
}
