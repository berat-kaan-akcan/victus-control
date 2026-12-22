import QtQuick
import VictusKontrol

// Percentages over time as one line. With `showRises` the stretches where the value went up are filled in.
Item {
    id: root
    property var points: [] // { t, v }: seconds since 1970 and percent, oldest first
    property real from: 0
    property real to: 1
    property real low: 0
    property real high: 100
    property bool showRises: false
    property bool showYear: false
    readonly property var tr: Qt.locale("tr_TR")
    readonly property real span: Math.max(1, to - from)
    readonly property int hovered: {
        if (!hover.hovered || points.length === 0)
            return -1;
        const t = from + (hover.point.position.x - plot.x) / plot.width * span;
        let best = 0;
        for (let i = 1; i < points.length; ++i)
            if (points[i].t <= t)
                best = i;
        // The line is straight between two points, so take whichever is nearer.
        return best + 1 < points.length && points[best + 1].t - t < t - points[best].t ? best + 1 : best;
    }
    // Full hours, days or dates below the line, never more than fit.
    readonly property var ticks: {
        const out = [], days = span / 86400;
        const d = new Date(from * 1000);
        const hourly = days <= 1.5;
        const step = hourly ? 6 : Math.max(1, Math.ceil(days / Math.max(2, Math.min(7, Math.floor(plot.width / 80)))));
        if (hourly)
            d.setHours(Math.ceil((d.getHours() + 0.01) / step) * step, 0, 0, 0);
        else
            d.setHours(24, 0, 0, 0);
        for (let i = 0; i < 12 && d.getTime() / 1000 <= to; ++i) {
            out.push({ t: d.getTime() / 1000, text: hourly ? d.toLocaleTimeString(tr, "HH:mm") : d.toLocaleDateString(tr, days <= 8 ? "ddd" : "d MMM") });
            if (hourly)
                d.setHours(d.getHours() + step);
            else
                d.setDate(d.getDate() + step);
        }
        return out;
    }

    implicitHeight: 140
    Accessible.role: Accessible.Chart

    function xOf(t) { return (t - from) / span * plot.width; }
    function yOf(v) { return plot.height - Math.max(0, Math.min(1, (v - low) / (high - low))) * plot.height; }
    function when(t) {
        const d = new Date(t * 1000);
        return d.toLocaleString(tr, span > 8 * 86400 || showYear ? "d MMMM yyyy" : "ddd HH:mm");
    }

    Repeater {
        model: [root.low, (root.low + root.high) / 2, root.high]
        Item {
            required property real modelData
            y: plot.y + root.yOf(modelData)
            width: root.width
            Rectangle { x: plot.x; width: plot.width; height: 1; color: Theme.line; opacity: 0.6 }
            Txt { width: plot.x - 8; anchors.verticalCenter: parent.top; horizontalAlignment: Text.AlignRight; size: 12; color: Theme.muted; text: "%" + modelData.toLocaleString(root.tr, "f", modelData % 1 ? 1 : 0) }
        }
    }
    Repeater {
        model: root.ticks
        Txt {
            required property var modelData
            readonly property real middle: plot.x + root.xOf(modelData.t)
            x: middle - width / 2
            y: plot.y + plot.height + 6
            visible: x >= plot.x - 8 && x + width <= root.width + 4
            size: 12
            color: Theme.muted
            text: modelData.text
        }
    }
    Canvas {
        id: plot
        x: 48
        y: 8
        width: root.width - x - 6
        height: root.height - y - 26
        readonly property var redraw: [root.points, root.from, root.to, root.low, root.high, root.hovered, Theme.accent, width, height]
        onRedrawChanged: requestPaint()
        onPaint: {
            const c = getContext("2d"), p = root.points;
            c.reset();
            if (p.length === 0)
                return;
            if (root.showRises) {
                c.fillStyle = Qt.alpha(Theme.accent, 0.25);
                for (let i = 1; i < p.length; ++i) {
                    if (p[i].v <= p[i - 1].v)
                        continue;
                    c.beginPath();
                    c.moveTo(root.xOf(p[i - 1].t), height);
                    c.lineTo(root.xOf(p[i - 1].t), root.yOf(p[i - 1].v));
                    for (; i < p.length && p[i].v > p[i - 1].v; ++i)
                        c.lineTo(root.xOf(p[i].t), root.yOf(p[i].v));
                    c.lineTo(root.xOf(p[i - 1].t), height);
                    c.fill();
                }
            }
            c.strokeStyle = c.fillStyle = Theme.accent;
            c.lineWidth = 2;
            c.lineJoin = "round";
            c.beginPath();
            for (let i = 0; i < p.length; ++i)
                c.lineTo(root.xOf(p[i].t), root.yOf(p[i].v));
            c.stroke();
            if (root.hovered >= 0) {
                c.beginPath();
                c.arc(root.xOf(p[root.hovered].t), root.yOf(p[root.hovered].v), 4, 0, 2 * Math.PI);
                c.fill();
            }
        }
    }
    HoverHandler { id: hover }
    Tip {
        readonly property var at: root.hovered < 0 ? null : root.points[root.hovered]
        visible: at !== null
        x: at ? Math.max(0, Math.min(root.width - width, plot.x + root.xOf(at.t) - width / 2)) : 0
        y: at ? plot.y + root.yOf(at.v) - height - 10 : 0
        text: at ? "%" + at.v.toLocaleString(root.tr, "f", root.high - root.low < 100 ? 1 : 0) + ", " + root.when(at.t) : ""
    }
}
