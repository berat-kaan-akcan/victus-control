import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var now: Backend.now
    readonly property var statusNames: ({
        "Full": "Dolu", "Charging": "Şarj oluyor", "Discharging": "Pilden çalışıyor", "Not charging": "Fişte, şarj olmuyor"
    })
    title: "Pil"
    RowLayout {
        Layout.fillWidth: true
        spacing: 32
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            spacing: 10
            Fact { title: "Doluluk"; value: Theme.percent(root.now.batteryPercent); detail: root.statusNames[root.now.batteryStatus] ?? "" }
            Meter { share: (root.now.batteryPercent ?? 0) / 100 }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            spacing: 10
            Fact { title: "Pil sağlığı"; value: Theme.percent(root.now.batteryHealth); detail: "Yeni hâline göre kapasite" }
            Meter { share: (root.now.batteryHealth ?? 0) / 100 }
        }
    }
    Notice { text: "Şarj sınırı henüz uygulanmıyor. Seçimlerin kaydedilir. BIOS'un sınırı kabul edip etmediği pil sürücüsü eklenince belli olacak." }
    ChargeSettings {}
}
