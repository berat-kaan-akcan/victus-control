import QtQuick
import QtQuick.Shapes
import VictusKontrol

// 24x24 stroke icons.
Item {
    id: root
    required property string name
    property color color: Theme.text
    readonly property var paths: ({
        "gauge": "M4.9 19a10 10 0 1 1 14.2 0M12 13l4-5",
        "profiles": "M12 4l2.500 5.200 5.700.800-4.100 4 1 5.700-5.100-2.700-5.100 2.700 1-5.700-4.100-4 5.700-.800z",
        "fan": "M12 12c0-4 1-8 4.5-8S20 9 12 12zM12 12c4 0 8 1 8 4.5S15 20 12 12zM12 12c0 4-1 8-4.500 8S4 15 12 12zM12 12c-4 0-8-1-8-4.500S9 4 12 12z",
        "game": "M7.500 7h9a5 5 0 0 1 4.900 4l.900 4.500a2.300 2.300 0 0 1-4 1.900L16.500 15h-9l-1.800 2.400a2.300 2.300 0 0 1-4-1.900L2.600 11a5 5 0 0 1 4.900-4zM8.500 9.500v3M7 11h3M15.500 11h.01M17.500 11h.01",
        "keyboard": "M3 6h18v12H3zM7 10h.01M11 10h.01M15 10h.01M17.500 10h.01M8 14h8",
        "battery": "M3 7h15v10H3zM21 10.500v3M6.500 10v4M10 10v4",
        "memory": "M4 7h16v9H4zM8 10.500v2M12 10.500v2M16 10.500v2M7 16v3M12 16v3M17 16v3",
        "disk": "M3 8h18v8H3zM6 11h5v2H6zM14.500 12h.01M17.500 12h.01",
        "gpu": "M3 6h18v10H3zM6 16v3M10 16v3M15.500 11m-2.500 0a2.500 2.500 0 1 0 5 0a2.500 2.500 0 1 0-5 0M6 10h3",
        "drivers": "M12 4v10M8 10.500l4 4 4-4M4 16v4h16v-4",
        "settings": "M4 7h9M19 7h1M4 17h1M11 17h9M16 7m-2.500 0a2.500 2.500 0 1 0 5 0a2.500 2.500 0 1 0-5 0M8 17m-2.500 0a2.500 2.500 0 1 0 5 0a2.500 2.500 0 1 0-5 0",
        "bell": "M6 16.500V11a6 6 0 0 1 12 0v5.500l1.500 1.500h-15zM10 20.500a2.200 2.200 0 0 0 4 0M12 5V3.500",
        "quiet": "M19.500 14.500A8 8 0 1 1 9.500 4.500a6.500 6.500 0 0 0 10 10z",
        "balanced": "M12 4v16M7 20h10M5 7h14M5 7l-2.500 6h5zM19 7l-2.500 6h5z",
        "performance": "M13 3L5 13.500h6L10 21l8-10.500h-6z",
        "warning": "M12 4l9 16H3zM12 10v4.500M12 17.200v.1"
    })

    implicitWidth: 22
    implicitHeight: 22

    Shape {
        width: 24
        height: 24
        scale: root.width / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: root.color
            strokeWidth: 1.7
            fillColor: "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: root.paths[root.name] ?? "" }
        }
    }
}
