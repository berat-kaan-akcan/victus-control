import QtQuick
import QtQuick.Shapes
import VictusKontrol

// Rev counter. With `editable`, drag the handle on the arc (or use the arrow keys) to set a speed.
Item {
    id: root
    property string label
    property var rpm            // measured, undefined when unknown
    property bool editable: false
    property int target: 0      // the speed the user asked for
    readonly property int maxRpm: 5800
    readonly property int minRpm: 2000
    readonly property real startAngle: 135
    readonly property real sweep: 270
    readonly property real thickness: Math.max(10, width * 0.055)
    readonly property real arcRadius: width / 2 - thickness / 2 - 4
    signal picked(int rpm)

    implicitWidth: 250
    implicitHeight: width * 0.87 + 24
    activeFocusOnTab: editable

    Accessible.role: editable ? Accessible.Slider : Accessible.StaticText
    Accessible.name: label + (editable ? ", ayarlanan devir " + target : ", devir " + (rpm ?? "bilinmiyor"))
    Keys.enabled: editable
    Keys.onUpPressed: pick(target + 100)
    Keys.onRightPressed: pick(target + 100)
    Keys.onDownPressed: pick(target - 100)
    Keys.onLeftPressed: pick(target - 100)

    function pick(value) {
        const v = Math.max(minRpm, Math.min(maxRpm, Math.round(value / 100) * 100));
        if (v !== target)
            picked(v);
    }
    function angleFor(value) { return startAngle + sweep * Math.max(0, Math.min(1, value / maxRpm)); }
    function pointAt(angle, distance) {
        const a = angle * Math.PI / 180;
        return Qt.point(width / 2 + Math.cos(a) * distance, width / 2 + Math.sin(a) * distance);
    }

    component Arc: ShapePath {
        id: arc
        property real begin: root.startAngle
        property real length: root.sweep
        fillColor: "transparent"
        strokeWidth: root.thickness
        capStyle: ShapePath.RoundCap
        PathAngleArc {
            centerX: root.width / 2
            centerY: root.width / 2
            radiusX: root.arcRadius
            radiusY: root.arcRadius
            startAngle: arc.begin
            sweepAngle: arc.length
        }
    }

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        Arc { strokeColor: Theme.raised }
        Arc {
            strokeColor: root.rpm === undefined ? "transparent" : Theme.accent
            length: root.sweep * Math.max(0.004, Math.min(1, (root.rpm ?? 0) / root.maxRpm))
            Behavior on length { NumberAnimation { duration: 500; easing.type: Easing.OutCubic } }
        }
    }

    // Scale in thousands, like the rev counter in a car.
    Repeater {
        model: root.width < 165 ? [] : 6 // too crowded on a small dial
        Txt {
            required property int index
            readonly property point at: root.pointAt(root.angleFor(index * 1000), root.arcRadius - root.thickness / 2 - 15)
            x: at.x - width / 2
            y: at.y - height / 2
            text: index
            size: Theme.small
            color: Theme.muted
        }
    }

    Column {
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.width / 2 - height / 2
        Txt {
            anchors.horizontalCenter: parent.horizontalCenter
            text: root.rpm ?? "–"
            size: Math.round(root.width * 0.18)
            font.weight: Font.DemiBold
        }
        Txt {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "devir/dk"
            size: Theme.small
            color: Theme.muted
        }
    }
    Txt {
        anchors.horizontalCenter: parent.horizontalCenter
        y: root.width * 0.87
        text: root.label
        font.weight: Font.Medium
    }

    Rectangle {
        id: handle
        objectName: "dialHandle"
        readonly property point at: root.pointAt(root.angleFor(root.target), root.arcRadius)
        visible: root.editable
        width: root.thickness + 12
        height: width
        radius: width / 2
        x: at.x - width / 2
        y: at.y - height / 2
        color: Theme.text
        border.width: 3
        border.color: root.activeFocus ? Theme.accent : Theme.ink
        Tip { visible: root.visible && root.editable && (drag.pressed || root.activeFocus); text: root.target + " devir/dk" }
    }
    MouseArea {
        id: drag
        anchors.fill: parent
        enabled: root.editable
        preventStealing: true
        cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
        function follow(mouse) {
            const dx = mouse.x - root.width / 2, dy = mouse.y - root.width / 2;
            let along = Math.atan2(dy, dx) * 180 / Math.PI - root.startAngle;
            along = (along % 360 + 360) % 360;
            if (along > root.sweep) // in the open part at the bottom: snap to the nearer end
                along = along > root.sweep + (360 - root.sweep) / 2 ? 0 : root.sweep;
            root.pick(along / root.sweep * root.maxRpm);
        }
        onPressed: mouse => {
            const d = Math.hypot(mouse.x - root.width / 2, mouse.y - root.width / 2);
            if (Math.abs(d - root.arcRadius) > root.thickness + 10) {
                mouse.accepted = false;
                return;
            }
            root.forceActiveFocus();
            follow(mouse);
        }
        onPositionChanged: mouse => follow(mouse)
    }
}
