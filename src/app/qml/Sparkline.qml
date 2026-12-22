import QtQuick
import VictusKontrol

// One series over the last two minutes. Gaps (missing readings) stay empty.
Canvas {
    id: root
    property var values: []
    property int capacity: 60
    property int stepSeconds: 2
    property real from: 30
    property real to: 100
    property string unit: ""
    property color lineColor: Theme.accent
    readonly property int hovered: {
        if (!hover.hovered || values.length === 0)
            return -1;
        const i = Math.round(hover.point.position.x / width * (capacity - 1)) - (capacity - values.length);
        return i >= 0 && i < values.length && known(i) ? i : -1;
    }

    implicitHeight: 56
    Accessible.role: Accessible.Chart

    function known(i) { return values[i] !== undefined && values[i] !== null; }
    function xAt(i) { return (i + capacity - values.length) / (capacity - 1) * (width - 4) + 2; }
    function yAt(i) {
        const share = Math.max(0, Math.min(1, (values[i] - from) / (to - from)));
        return height - 3 - share * (height - 6);
    }

    onValuesChanged: requestPaint()
    onHoveredChanged: requestPaint()
    onWidthChanged: requestPaint()
    onLineColorChanged: requestPaint()

    onPaint: {
        const c = getContext("2d");
        c.reset();
        c.strokeStyle = Theme.line;
        c.lineWidth = 1;
        c.beginPath();
        c.moveTo(0, height - 0.5);
        c.lineTo(width, height - 0.5);
        c.stroke();
        c.strokeStyle = lineColor;
        c.fillStyle = lineColor;
        c.lineWidth = 2;
        c.lineJoin = "round";
        c.beginPath();
        let drawing = false;
        for (let i = 0; i < values.length; ++i) {
            if (!known(i)) {
                drawing = false;
                continue;
            }
            if (drawing)
                c.lineTo(xAt(i), yAt(i));
            else
                c.moveTo(xAt(i), yAt(i));
            drawing = true;
        }
        c.stroke();
        if (hovered >= 0) {
            c.beginPath();
            c.arc(xAt(hovered), yAt(hovered), 4, 0, 2 * Math.PI);
            c.fill();
        }
    }

    HoverHandler { id: hover }
    Tip {
        visible: root.hovered >= 0
        x: root.hovered >= 0 ? root.xAt(root.hovered) - width / 2 : 0
        y: -height - 4
        text: root.hovered < 0 ? "" : Math.round(root.values[root.hovered]) + root.unit
            + ", " + (root.values.length - 1 - root.hovered) * root.stepSeconds + " sn önce"
    }
}
