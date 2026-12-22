import QtQuick
import QtQuick.Shapes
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
        Shape {
            anchors.fill: parent
            visible: root.checked
            preferredRendererType: Shape.CurveRenderer
            ShapePath {
                strokeColor: Theme.ink
                strokeWidth: 2.4
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                joinStyle: ShapePath.RoundJoin
                PathSvg { path: "M6.5 12.5l3.700 3.700 7.300-8" }
            }
        }
    }
}
