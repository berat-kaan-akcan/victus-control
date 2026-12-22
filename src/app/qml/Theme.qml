pragma Singleton
import QtQuick
import VictusKontrol

// The accent colour always shows which power mode the computer is really in.
QtObject {
    readonly property color ink: "#0f1629"
    readonly property color panel: "#182240"
    readonly property color raised: "#243156"
    readonly property color line: "#33426e"
    readonly property color text: "#eaf0fb"
    readonly property color muted: "#9dabcb"
    readonly property color warning: "#ffc857"
    readonly property color swap: "#5b6b98"

    readonly property var modeColors: ({ "low-power": "#5ed3b3", "balanced": "#6ea8ff", "performance": "#ff8466" })
    property color accent: modeColors[Backend.powerProfile] ?? modeColors.balanced
    Behavior on accent { ColorAnimation { duration: 250 } }

    readonly property int small: 13
    readonly property int body: 15
    readonly property int title: 20
    readonly property int figure: 34

    function dash(value, unit) { return value === undefined ? "–" : Math.round(value) + (unit ?? ""); }
    function percent(value) { return value === undefined ? "–" : "%" + Math.round(value); }
    function gigabytes(mb) { return (mb / 1024).toLocaleString(Qt.locale("tr_TR"), "f", 1) + " GB"; }
    function size(mb) {
        if (mb === undefined)
            return "–";
        return mb >= 1024 ? gigabytes(mb) : mb + " MB";
    }
}
