import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var now: Backend.now
    readonly property var s: Backend.settings
    title: "Güç"

    Notice {
        problem: true
        text: !Backend.serviceRunning ? "Fan servisi çalışmıyor. Seçimlerin kaydedilir ama uygulanmaz."
            : Backend.service.powerError ? "Güç sınırı uygulanamadı: " + Backend.service.powerError : ""
    }
    GridLayout {
        Layout.fillWidth: true
        columns: root.narrow ? 1 : 2
        columnSpacing: 32
        rowSpacing: 20
        uniformCellWidths: true
        Fact {
            title: "İşlemci"
            value: Theme.dash(root.now.cpuTemp, " °C")
            detail: Theme.percent(root.now.cpuUsage) + " kullanım, " + Theme.dash(root.now.cpuWatts, " W")
        }
        Fact {
            title: "Ekran kartı"
            value: root.now.gpuAsleep ? "Uyuyor" : Theme.dash(root.now.gpuTemp, " °C")
            detail: root.now.gpuAsleep ? "Bir uygulama isteyince uyanır"
                : Theme.percent(root.now.gpuUtil) + " kullanım, " + Theme.dash(root.now.gpuWatts, " W") + ", " + Theme.dash(root.now.gpuMhz, " MHz")
        }
    }

    Columns {
        wide: root.wide
        Panel {
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            enabled: Backend.service.cpuLimit !== "missing"
            SettingRow {
                title: "İşlemcinin gücünü sınırla"
                detail: root.s.cpuLimit ? "Daha serin ve sessiz çalışır, ağır işlerde biraz yavaşlar" : "Kapalı, işlemci ısınana kadar istediği gücü çeker"
                Toggle {
                    objectName: "cpuLimit"
                    checked: root.s.cpuLimit
                    Accessible.name: "İşlemcinin gücünü sınırla"
                    onClicked: Backend.set("cpuLimit", checked)
                }
            }
            SettingRow {
                visible: root.s.cpuLimit
                title: "Şarjda"
                Stepper { label: "Şarjda işlemci sınırı"; value: root.s.cpuWatts; from: 15; to: 55; step: 5; format: v => v + " W"; onPicked: v => Backend.set("cpuWatts", v) }
            }
            SettingRow {
                visible: root.s.cpuLimit
                title: "Pilde"
                Stepper { label: "Pilde işlemci sınırı"; value: root.s.cpuWattsBattery; from: 15; to: 55; step: 5; format: v => v + " W"; onPicked: v => Backend.set("cpuWattsBattery", v) }
            }
            Txt {
                Layout.fillWidth: true
                size: Theme.small
                color: Theme.muted
                wrapMode: Text.WordWrap
                text: "Bu modelde tam yükte ölçülen: sınırsız 97 °C. 45 W'ta 83 °C, hız %6 azalır. 35 W'ta 72 °C, hız %14 azalır. 25 W'ta 61 °C, hız %28 azalır."
            }
        }
        Panel {
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            SettingRow {
                title: "Ekran kartının hızını sınırla"
                detail: root.s.gpuLimit ? "Daha az güç çeker ve ısınır, oyunda kare hızı düşebilir" : "Kapalı, kart kendi en yüksek hızına çıkar"
                Toggle {
                    objectName: "gpuLimit"
                    checked: root.s.gpuLimit
                    Accessible.name: "Ekran kartının hızını sınırla"
                    onClicked: Backend.set("gpuLimit", checked)
                }
            }
            SettingRow {
                visible: root.s.gpuLimit
                title: "En yüksek hız"
                detail: Backend.service.gpuLimit === root.s.gpuMaxMhz ? "" : "Kart uyanınca uygulanır"
                Stepper { label: "Ekran kartı hız sınırı"; value: root.s.gpuMaxMhz; from: 1000; to: 2500; step: 100; format: v => v + " MHz"; onPicked: v => Backend.set("gpuMaxMhz", v) }
            }
            Txt {
                Layout.fillWidth: true
                size: Theme.small
                color: Theme.muted
                wrapMode: Text.WordWrap
                text: "NVIDIA bu kartta watt sınırına izin vermiyor, onun yerine hız sınırlanır. Hafif bir yükte 1500 MHz sınırı tüketimi 28 W'tan 16 W'a indirdi."
            }
        }
    }
    Panel {
        SettingRow {
            title: "Ekran kartı belleği"
            Txt { text: root.now.gpuMemTotal === undefined ? "–" : Theme.size(root.now.gpuMemUsed) + " / " + Theme.size(root.now.gpuMemTotal) }
        }
        SettingRow {
            title: "Ekran yenileme hızı"
            Txt { text: Backend.refreshRate > 0 ? Backend.refreshRate + " Hz" : "–" }
        }
    }
}
