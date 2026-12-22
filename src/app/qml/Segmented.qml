import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import VictusKontrol

// One choice out of a few: options is [{ value, text, icon? }].
Rectangle {
    id: root
    property var options: []
    property var current
    property int itemHeight: 38
    property bool strong: false // filled with the accent colour
    signal picked(var value)

    implicitHeight: itemHeight + 8
    implicitWidth: row.implicitWidth + 8
    // May shrink in a narrow window, down to the buttons' text.
    Layout.fillWidth: true
    Layout.maximumWidth: strong ? Number.POSITIVE_INFINITY : implicitWidth
    radius: 12
    color: strong ? Theme.panel : Theme.ink
    border.width: strong ? 0 : 1
    border.color: Theme.line
    opacity: enabled ? 1 : 0.5

    RowLayout {
        id: row
        anchors { fill: parent; margins: 4 }
        spacing: 4
        uniformCellSizes: root.strong
        Repeater {
            model: root.options
            T.AbstractButton {
                id: button
                required property var modelData
                objectName: "choice-" + modelData.value
                readonly property bool selected: root.current === modelData.value
                readonly property color ink: selected ? (root.strong ? Theme.ink : Theme.text) : Theme.muted

                Layout.fillWidth: true
                Layout.minimumWidth: inner.implicitWidth + 8
                Layout.fillHeight: true
                implicitWidth: inner.implicitWidth + 28
                hoverEnabled: true
                text: modelData.text
                Accessible.role: Accessible.RadioButton
                Accessible.name: text
                Accessible.checked: selected
                onClicked: root.picked(modelData.value)

                background: Rectangle {
                    radius: 9
                    color: button.selected ? (root.strong ? Theme.accent : Theme.raised)
                        : button.hovered ? Qt.alpha(Theme.raised, 0.5) : "transparent"
                    border.width: button.visualFocus ? 2 : 0
                    border.color: Theme.text
                }
                contentItem: Item {
                    RowLayout {
                        id: inner
                        anchors.centerIn: parent
                        width: Math.min(implicitWidth, parent.width)
                        spacing: 8
                        Loader {
                            active: button.modelData.icon !== undefined
                            visible: active
                            sourceComponent: Icon { name: button.modelData.icon; color: button.ink; implicitWidth: 20; implicitHeight: 20 }
                        }
                        Txt {
                            Layout.fillWidth: true
                            text: button.text
                            color: button.ink
                            font.weight: button.selected ? Font.DemiBold : Font.Normal
                        }
                    }
                }
            }
        }
    }
}
