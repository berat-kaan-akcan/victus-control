import QtQuick
import VictusKontrol

// A small drawing of the keyboard in the chosen light.
Item {
    id: root
    property color light: "white"
    property real level: 1 // 0 is off
    readonly property var rows: [
        [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2],
        [1.5, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1.5],
        [1.8, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2.2],
        [1.3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2.7],
        [1.3, 1, 1, 1, 5.7, 1, 1, 1, 1, 1]
    ]
    readonly property real gap: 5
    readonly property real unit: width / 15
    readonly property color glow: Qt.tint(Theme.raised, Qt.alpha(light, level === 0 ? 0 : 0.25 + 0.75 * level))

    implicitHeight: unit * 0.82 * rows.length
    Accessible.ignored: true

    Column {
        Repeater {
            model: root.rows
            Row {
                id: line
                required property var modelData
                Repeater {
                    model: line.modelData
                    Item {
                        required property real modelData
                        width: modelData * root.unit
                        height: root.unit * 0.82
                        Rectangle {
                            anchors { fill: parent; margins: root.gap / 2 }
                            radius: 5
                            color: Theme.ink
                            border.width: 2
                            border.color: root.glow
                            Rectangle {
                                anchors.centerIn: parent
                                width: Math.min(parent.width * 0.4, 14)
                                height: 3
                                radius: 1.5
                                color: root.glow
                            }
                            Behavior on border.color { ColorAnimation { duration: 150 } }
                        }
                    }
                }
            }
        }
    }
}
