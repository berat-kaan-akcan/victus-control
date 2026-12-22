import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var now: Backend.now
    // The whole page fits the window without scrolling, so the dials give way first.
    readonly property int dialSize: !wide ? Math.min(210, (width - 48) / 2)
        : Math.max(140, Math.min(210, (width - 432) / 2, (space - 443) / 0.87))

    title: "Genel"

    Notice {
        problem: true
        text: root.now.supported === false ? "Bu bilgisayar desteklenen model değil (kart 8BBE bekleniyordu). Yalnızca ölçümler gösterilir." : ""
    }

    Notice {
        text: Backend.game.game ? "Oyun modu: " + Backend.game.game + " açık." + (Backend.game.performance ? " Oyun kapanınca önceki güç moduna dönülür." : "") : ""
    }

    Segmented {
        Layout.fillWidth: true
        strong: true
        itemHeight: 48
        current: Backend.powerProfile
        options: [
            { value: "low-power", text: "Sessiz", icon: "quiet" },
            { value: "balanced", text: "Dengeli", icon: "balanced" },
            { value: "performance", text: "Performans", icon: "performance" }
        ]
        onPicked: value => Backend.setPowerProfile(value)
    }

    component SourceRow: SettingRow {
        id: sourceRow
        required property string source
        required property string name
        property bool active: false
        title: active ? name + " (şu an)" : name
        Segmented {
            objectName: sourceRow.source + "Modes"
            current: Backend.sourceModes[sourceRow.source]
            options: [
                { value: "low-power", text: "Sessiz" },
                { value: "balanced", text: "Dengeli" },
                { value: "performance", text: "Performans" },
                { value: "", text: "Değiştirme" }
            ]
            onPicked: value => Backend.setSourceMode(sourceRow.source, value)
        }
    }

    component Part: ColumnLayout {
        id: part
        property string title
        property string figure
        property string detail
        property var history
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        spacing: 2
        Txt { Layout.fillWidth: true; text: part.title; color: Theme.muted }
        Txt { Layout.fillWidth: true; text: part.figure; size: 44; font.weight: Font.Medium }
        Txt { Layout.fillWidth: true; text: part.detail; color: Theme.muted }
        Sparkline {
            Layout.fillWidth: true
            Layout.topMargin: 12
            Layout.preferredHeight: root.wide ? Math.max(24, Math.min(56, root.dialSize * 0.87 - 126)) : 56
            values: part.history
            unit: " °C"
            Accessible.name: part.title + " sıcaklığı, son 2 dakika"
        }
    }
    component CpuPart: Part {
        title: "İşlemci"
        figure: Theme.dash(root.now.cpuTemp, " °C")
        detail: Theme.percent(root.now.cpuUsage) + " kullanım, " + Theme.dash(root.now.cpuWatts, " W")
        history: Backend.cpuTempHistory
    }
    component GpuPart: Part {
        title: "Ekran kartı"
        figure: root.now.gpuAsleep ? "Uyuyor" : Theme.dash(root.now.gpuTemp, " °C")
        detail: root.now.gpuAsleep ? "Güç harcamıyor"
            : Theme.percent(root.now.gpuUtil) + " kullanım, " + Theme.dash(root.now.gpuWatts, " W")
        history: Backend.gpuTempHistory
    }
    component Dials: RowLayout {
        spacing: 12
        Layout.alignment: Qt.AlignHCenter
        FanDial { label: "İşlemci fanı"; rpm: root.now.fan1; Layout.preferredWidth: root.dialSize; Layout.preferredHeight: root.dialSize * 0.87 + 24 }
        FanDial { label: "Ekran kartı fanı"; rpm: root.now.fan2; Layout.preferredWidth: root.dialSize; Layout.preferredHeight: root.dialSize * 0.87 + 24 }
    }

    // The instrument cluster: part, two rev counters, part.
    RowLayout {
        visible: root.wide
        Layout.fillWidth: true
        spacing: 28
        CpuPart {}
        Dials {}
        GpuPart {}
    }
    ColumnLayout {
        visible: !root.wide
        Layout.fillWidth: true
        spacing: 24
        Dials {}
        RowLayout {
            Layout.fillWidth: true
            spacing: 24
            CpuPart {}
            GpuPart {}
        }
    }

    component Reading: ColumnLayout {
        id: reading
        property string title
        property string figure
        property string detail
        property real share: -1 // below 0: no bar
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignTop
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Txt { Layout.alignment: Qt.AlignBaseline; text: reading.title; color: Theme.muted }
            Txt { Layout.alignment: Qt.AlignBaseline; text: reading.figure; size: Theme.title; font.weight: Font.Medium }
            Txt { Layout.fillWidth: true; Layout.alignment: Qt.AlignBaseline; text: reading.detail; size: Theme.small; color: Theme.muted; horizontalAlignment: Text.AlignRight }
        }
        Meter { visible: reading.share >= 0; share: reading.share }
    }
    Panel {
        GridLayout {
            Layout.fillWidth: true
            columns: root.wide ? 3 : 1
            columnSpacing: 32
            rowSpacing: 16
            uniformCellWidths: true
            Reading {
                title: "Bellek"
                figure: Theme.size(root.now.memUsed)
                detail: "/ " + Theme.size(root.now.memTotal) + (root.now.ramTemp === undefined ? "" : ", " + Theme.dash(root.now.ramTemp, " °C"))
                share: (root.now.memUsed ?? 0) / (root.now.memTotal ?? 1)
            }
            Reading {
                title: "Pil"
                figure: Theme.percent(root.now.batteryPercent)
                detail: root.now.batteryTime === undefined ? "Sağlığı " + Theme.percent(root.now.batteryHealth)
                    : root.now.batteryStatus === "Charging" ? "Sınıra " + root.now.batteryTime : root.now.batteryTime + " kaldı"
                share: (root.now.batteryPercent ?? 0) / 100
            }
            Reading {
                title: "SSD"
                figure: Theme.dash(root.now.nvmeTemp, " °C")
                detail: Backend.disks.length ? "Sağlığı " + Theme.percent(Math.min(...Backend.disks.map(d => d.health))) : "Disk sıcaklığı"
            }
        }
    }

    Panel {
        visible: Backend.sourceModes.plugged !== undefined
        GridLayout {
            Layout.fillWidth: true
            columns: root.wide ? 2 : 1
            columnSpacing: 16
            rowSpacing: 4
            Txt { text: "Fişe göre mod"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
            Txt {
                Layout.fillWidth: true
                size: Theme.small
                color: Theme.muted
                wrapMode: Text.WordWrap
                horizontalAlignment: root.wide ? Text.AlignRight : Text.AlignLeft
                text: "Fişi takıp çıkarınca mod kendiliğinden değişir, pencere kapalıyken de"
            }
        }
        GridLayout {
            Layout.fillWidth: true
            columns: root.wide ? 2 : 1
            columnSpacing: 24
            rowSpacing: 12
            uniformCellWidths: true
            SourceRow { source: "plugged"; name: "Şarjda"; active: root.now.plugged === true }
            SourceRow { source: "battery"; name: "Pilde"; active: root.now.plugged === false }
        }
        SettingRow {
            title: "Pilde ekranı 60 Hz yap"
            detail: "Pil daha uzun gider. Şarja takınca 144 Hz'e döner"
            Toggle {
                checked: Backend.sourceModes.slowScreen === true
                Accessible.name: "Pilde ekranı 60 Hz yap"
                onClicked: Backend.setSlowScreenOnBattery(checked)
            }
        }
    }
}
