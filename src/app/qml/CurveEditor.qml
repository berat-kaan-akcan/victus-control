import QtQuick
import VictusKontrol

// Temperature across, fan speed up. Drag a point, or focus it and use the arrow keys.
Item {
    id: root
    required property int fan
    property bool inRpm: true
    property var currentTemp
    readonly property var points: Backend.settings["fanCurve" + fan]
    readonly property real minTemp: 30
    readonly property real maxTemp: 100

    implicitHeight: 300

    function xFor(t) { return plot.x + (t - minTemp) / (maxTemp - minTemp) * plot.width; }
    function yFor(p) { return plot.y + (1 - p / 100) * plot.height; }
    function speed(p) { return inRpm ? String(Math.ceil(p * 58 / 100) * 100) : "%" + p; }

    onPointsChanged: line.requestPaint()

    Item {
        id: plot
        anchors { fill: parent; leftMargin: 48; rightMargin: 16; topMargin: 24; bottomMargin: 28 }
    }
    Repeater {
        model: [0, 25, 50, 75, 100]
        Item {
            required property int modelData
            x: plot.x
            y: root.yFor(modelData)
            width: plot.width
            Rectangle { width: parent.width; height: 1; color: Theme.line; opacity: 0.6 }
            Txt {
                anchors { right: parent.left; rightMargin: 8; verticalCenter: parent.top }
                text: root.speed(parent.modelData)
                size: Theme.small
                color: Theme.muted
            }
        }
    }
    Rectangle {
        visible: root.currentTemp !== undefined
        x: visible ? root.xFor(Math.max(root.minTemp, Math.min(root.maxTemp, root.currentTemp))) : 0
        y: plot.y
        width: 1
        height: plot.height
        color: Theme.text
        opacity: 0.6
        Txt {
            anchors { bottom: parent.top; bottomMargin: 2; horizontalCenter: parent.horizontalCenter }
            text: "Şu an " + Math.round(root.currentTemp ?? 0) + " °C"
            size: Theme.small
        }
    }
    Canvas {
        id: line
        property color stroke: Theme.accent
        anchors.fill: parent
        onStrokeChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const c = getContext("2d");
            c.reset();
            const p = root.points;
            if (!p || p.length === 0)
                return;
            c.beginPath();
            c.moveTo(plot.x, root.yFor(p[0].percent));
            for (const q of p)
                c.lineTo(root.xFor(q.temp), root.yFor(q.percent));
            c.lineTo(plot.x + plot.width, root.yFor(p[p.length - 1].percent));
            c.strokeStyle = stroke;
            c.lineWidth = 2;
            c.lineJoin = "round";
            c.stroke();
            c.lineTo(plot.x + plot.width, plot.y + plot.height);
            c.lineTo(plot.x, plot.y + plot.height);
            c.closePath();
            c.globalAlpha = 0.1;
            c.fillStyle = stroke;
            c.fill();
        }
    }
    Repeater {
        model: root.points.length
        Item {
            id: handle
            objectName: "curvePoint" + index
            required property int index
            readonly property var point: root.points[index] ?? { temp: 0, percent: 0 }
            width: 36
            height: 36
            x: root.xFor(point.temp) - width / 2
            y: root.yFor(point.percent) - height / 2
            activeFocusOnTab: true
            Accessible.role: Accessible.Slider
            Accessible.name: point.temp + " derecede fan hızı " + root.speed(point.percent)
            Keys.onUpPressed: Backend.setCurvePoint(root.fan, index, point.percent + 5)
            Keys.onDownPressed: Backend.setCurvePoint(root.fan, index, point.percent - 5)

            Rectangle {
                anchors.centerIn: parent
                width: drag.containsMouse || drag.pressed ? 20 : 16
                height: width
                radius: width / 2
                color: Theme.text
                border.width: 3
                border.color: handle.activeFocus ? Theme.accent : Theme.panel
            }
            Tip {
                visible: root.visible && (drag.pressed || drag.containsMouse || handle.activeFocus)
                text: handle.point.temp + " °C: " + root.speed(handle.point.percent) + (root.inRpm ? " devir/dk" : "")
            }
            MouseArea {
                id: drag
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                cursorShape: Qt.SizeVerCursor
                onPressed: handle.forceActiveFocus()
                onPositionChanged: mouse => {
                    if (!pressed)
                        return;
                    const y = mapToItem(plot, mouse.x, mouse.y).y;
                    const percent = Math.round(Math.max(0, Math.min(1, 1 - y / plot.height)) * 100);
                    if (percent !== handle.point.percent)
                        Backend.setCurvePoint(root.fan, handle.index, percent);
                }
            }
        }
    }
    Repeater {
        model: root.points
        Txt {
            required property var modelData
            x: root.xFor(modelData.temp) - width / 2
            y: plot.y + plot.height + 8
            text: modelData.temp + " °C"
            size: Theme.small
            color: Theme.muted
        }
    }
}
