import QtQuick
import QtQuick.Templates as T
import VictusKontrol

T.CheckBox {
    id: root
    implicitWidth: 24
    implicitHeight: 24
    hoverEnabled: true
    indicator: Rectangle {
        width: 24
        height: 24
        radius: 7
        color: root.checked ? Theme.accent : Theme.ink
        border.width: root.visualFocus ? 2 : root.checked ? 0 : 1
        border.color: root.visualFocus ? Theme.text : root.hovered ? Theme.muted : Theme.line
        // Plain rectangles, because a Shape is not cut off at the edge of a scrolling list.
        component Stroke: Rectangle {
            height: 2.4
            radius: 1.2
            color: Theme.ink
            antialiasing: true
            transformOrigin: Item.Left
            visible: root.checked
        }
        Stroke { x: 6.5; y: 11.3; width: 5.8; rotation: 45 }
        Stroke { x: 9.9; y: 15.2; width: 11.4; rotation: -47.6 }
    }
}
