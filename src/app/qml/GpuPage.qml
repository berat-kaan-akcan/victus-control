import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import VictusKontrol

PageFrame {
    id: root
    readonly property var now: Backend.now
    title: "Ekran kartı"
    RowLayout {
        Layout.fillWidth: true
        spacing: 32
        Fact {
            title: "RTX 4050"
            value: root.now.gpuAsleep ? "Uyuyor" : Theme.dash(root.now.gpuTemp, " °C")
            detail: root.now.gpuAsleep ? "Bir uygulama isteyince uyanır" : Theme.dash(root.now.gpuWatts, " W")
        }
        Fact { title: "Kullanım"; value: Theme.percent(root.now.gpuUtil); detail: Theme.dash(root.now.gpuMhz, " MHz") }
    }
    Sparkline {
        Layout.fillWidth: true
        implicitHeight: 90
        values: Backend.gpuTempHistory
        unit: " °C"
        Accessible.name: "Ekran kartı sıcaklığı, son 2 dakika"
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
        SettingRow { title: "NVIDIA sürücüsü"; Txt { text: Backend.versions.nvidia || "–" } }
    }
    Notice { text: "Hız sınırı, ekran kartı modu ve 60/144 Hz seçimi henüz eklenmedi. Kart boştayken uyuyabilsin diye ölçüm 30 saniyede bire iner." }
}
