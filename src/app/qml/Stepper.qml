import QtQuick
import QtQuick.Templates as T
import VictusKontrol

// Minus, value, plus. Shows what is stored, so a corrected value is visible at once.
Row {
    id: root
    property int value
    property int from: 0
    property int to: 100
    property int step: 1
    property string label
    property var format: v => String(v)
    signal picked(int value)

    spacing: 4
    opacity: enabled ? 1 : 0.5

    component Knob: T.AbstractButton {
        id: knob
        required property int delta
        width: 34
        height: 34
        hoverEnabled: true
        autoRepeat: true
        enabled: root.value + delta >= root.from && root.value + delta <= root.to
        opacity: enabled ? 1 : 0.35
        onClicked: root.picked(root.value + delta)
        background: Rectangle {
            radius: 9
            color: knob.pressed ? Theme.line : knob.hovered ? Theme.raised : Qt.alpha(Theme.raised, 0.6)
            border.width: knob.visualFocus ? 2 : 0
            border.color: Theme.text
        }
        contentItem: Item {
            Rectangle { anchors.centerIn: parent; width: 12; height: 2; color: Theme.text }
            Rectangle { anchors.centerIn: parent; width: 2; height: 12; color: Theme.text; visible: knob.delta > 0 }
        }
    }

    Knob { delta: -root.step; Accessible.name: root.label + ", azalt" }
    Txt {
        width: 92
        height: 34
        text: root.format(root.value)
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.weight: Font.DemiBold
    }
    Knob { delta: root.step; Accessible.name: root.label + ", artır" }
}
