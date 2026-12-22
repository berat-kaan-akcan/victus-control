import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var now: Backend.now
    readonly property bool wide: width > 860
    readonly property int dialSize: Math.min(210, (width - 48) / 2)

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
        property bool active: false
        detail: active ? "Şu an bu kullanılıyor" : ""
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
        Layout.topMargin: 12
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

    Panel {
        Layout.topMargin: 12
        GridLayout {
            Layout.fillWidth: true
            columns: root.wide ? 3 : 1
            columnSpacing: 32
            rowSpacing: 20
            uniformCellWidths: true
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 10
                Fact {
                    title: "Bellek"
                    value: Theme.size(root.now.memUsed)
                    detail: Theme.size(root.now.memTotal) + " içinden"
                }
                Meter { share: (root.now.memUsed ?? 0) / (root.now.memTotal ?? 1) }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignTop
                spacing: 10
                Fact {
                    title: "Pil"
                    value: Theme.percent(root.now.batteryPercent)
                    detail: "Pil sağlığı " + Theme.percent(root.now.batteryHealth)
                }
                Meter { share: (root.now.batteryPercent ?? 0) / 100 }
            }
            Fact {
                title: "SSD"
                value: Theme.dash(root.now.nvmeTemp, " °C")
                detail: "Disk sıcaklığı"
            }
        }
    }

    Panel {
        visible: Backend.sourceModes.plugged !== undefined
        Txt { Layout.fillWidth: true; text: "Fişe göre mod"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
        SourceRow { source: "plugged"; title: "Şarjda"; active: root.now.plugged === true }
        SourceRow { source: "battery"; title: "Pilde"; active: root.now.plugged === false }
        SettingRow {
            title: "Pilde ekranı 60 Hz yap"
            detail: "Pil daha uzun gider. Şarja takınca 144 Hz'e döner"
            Toggle {
                checked: Backend.sourceModes.slowScreen === true
                Accessible.name: "Pilde ekranı 60 Hz yap"
                onClicked: Backend.setSlowScreenOnBattery(checked)
            }
        }
        Txt {
            Layout.fillWidth: true
            size: Theme.small
            color: Theme.muted
            wrapMode: Text.WordWrap
            text: "Fişi takıp çıkarınca mod kendiliğinden değişir, bu pencere kapalıyken de. Yukarıdaki düğmelerle yaptığın seçim bir sonraki değişime kadar geçerlidir."
        }
    }
}
