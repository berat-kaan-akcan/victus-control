import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import VictusKontrol

// Ready-made colours and a hue strip for everything in between.
ColumnLayout {
    id: root
    property color current
    signal picked(string color)
    readonly property var presets: [
        { name: "Beyaz", value: "#ffffff" }, { name: "Kırmızı", value: "#ff0000" },
        { name: "Turuncu", value: "#ff5a00" }, { name: "Sarı", value: "#ffc800" },
        { name: "Yeşil", value: "#00ff00" }, { name: "Turkuaz", value: "#00ffc8" },
        { name: "Mavi", value: "#0050ff" }, { name: "Mor", value: "#8c00ff" }, { name: "Pembe", value: "#ff0096" }
    ]
    spacing: 18

    Flow {
        Layout.fillWidth: true
        spacing: 10
        Repeater {
            model: root.presets
            T.AbstractButton {
                id: swatch
                required property var modelData
                readonly property bool selected: Qt.colorEqual(root.current, modelData.value)
                objectName: "swatch" + modelData.value
                width: 40
                height: 40
                hoverEnabled: true
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.name
                Accessible.checked: selected
                onClicked: root.picked(modelData.value)
                background: Rectangle {
                    radius: 20
                    color: "transparent"
                    border.width: swatch.selected || swatch.visualFocus ? 2 : swatch.hovered ? 1 : 0
                    border.color: swatch.selected || swatch.visualFocus ? Theme.text : Theme.muted
                }
                contentItem: Item {
                    Rectangle { anchors { fill: parent; margins: 5 } radius: 15; color: swatch.modelData.value }
                }
                Tip { visible: swatch.hovered; text: swatch.modelData.name }
            }
        }
    }

    T.Slider {
        id: hue
        objectName: "hueStrip"
        Layout.fillWidth: true
        implicitHeight: 28
        from: 0
        to: 0.999
        value: Math.max(0, root.current.hsvHue)
        stepSize: 0.01
        Accessible.name: "Renk tonu"
        onMoved: root.picked(Qt.hsva(value, 1, 1, 1).toString())
        background: Rectangle {
            y: (hue.height - height) / 2
            width: hue.width
            height: 12
            radius: 6
            border.width: hue.visualFocus ? 2 : 0
            border.color: Theme.text
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#ff0000" }
                GradientStop { position: 1 / 6; color: "#ffff00" }
                GradientStop { position: 2 / 6; color: "#00ff00" }
                GradientStop { position: 3 / 6; color: "#00ffff" }
                GradientStop { position: 4 / 6; color: "#0000ff" }
                GradientStop { position: 5 / 6; color: "#ff00ff" }
                GradientStop { position: 1; color: "#ff0000" }
            }
        }
        handle: Rectangle {
            visible: root.current.hsvSaturation > 0 // white has no place on the strip
            x: hue.visualPosition * (hue.width - width)
            y: (hue.height - height) / 2
            width: 24
            height: 24
            radius: 12
            color: root.current
            border.width: 3
            border.color: Theme.text
        }
    }
}
