import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var s: Backend.settings
    title: "Ayarlar"

    component Heading: Txt { Layout.fillWidth: true; Layout.topMargin: 8; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }

    Heading { text: "Saatin yanındaki simge" }
    Panel {
        SettingRow {
            title: "Simgeyi göster"
            detail: "Sağ tıklayınca güç ve fan modu değişir. Pencere kapalıyken de durur"
            Toggle { objectName: "trayIcon"; checked: root.s.trayIcon; Accessible.name: "Simgeyi göster"; onClicked: Backend.set("trayIcon", checked) }
        }
        SettingRow {
            visible: root.s.trayIcon
            title: "Simgede ne görünsün"
            detail: root.s.trayShows === "temp" ? "İşlemci sıcaklığı, güç modunun renginde" : "Yalnızca uygulamanın simgesi"
            Segmented {
                current: root.s.trayShows
                options: [{ value: "temp", text: "Sıcaklık" }, { value: "logo", text: "Simge" }]
                onPicked: v => Backend.set("trayShows", v)
            }
        }
    }

    Heading { text: "Fan güvenliği" }
    Panel {
        SettingRow {
            title: "Fan servisi çökerse"
            detail: "Fanların geçeceği güvenli durum"
            Segmented {
                current: root.s.fanFailsafe
                options: [{ value: "auto", text: "Otomatiğe dön" }, { value: "max", text: "Tam hıza çık" }]
                onPicked: v => Backend.set("fanFailsafe", v)
            }
        }
        SettingRow {
            title: "İşlemci bu sıcaklıkta tam fan"
            Stepper { label: "İşlemci sınırı"; value: root.s.cpuMaxTemp; from: 80; to: 95; format: v => v + " °C"; onPicked: v => Backend.set("cpuMaxTemp", v) }
        }
        SettingRow {
            title: "Ekran kartı bu sıcaklıkta tam fan"
            Stepper { label: "Ekran kartı sınırı"; value: root.s.gpuMaxTemp; from: 70; to: 87; format: v => v + " °C"; onPicked: v => Backend.set("gpuMaxTemp", v) }
        }
    }

    Heading { text: "Pil" }
    ChargeSettings {}

    Heading { text: "Bellek" }
    Panel {
        SettingRow {
            title: "RAM sıkışınca"
            detail: root.s.memoryPressureAction === "limit" ? "En çok RAM kullanan uygulamanın bekleyen belleği sıkıştırılır, uygulama kapanmaz"
                : root.s.memoryPressureAction === "notify" ? "Bildirimdeki düğmeyle en büyük uygulamanın belleğini sıkıştırabilirsin"
                : "Bellek izlenmez"
            Segmented {
                current: root.s.memoryPressureAction
                options: [{ value: "notify", text: "Bildir" }, { value: "limit", text: "Sıkıştır" }, { value: "nothing", text: "Hiçbir şey" }]
                onPicked: v => Backend.set("memoryPressureAction", v)
            }
        }
        SettingRow {
            title: "\"RAM temizle\" düğmesini göster"
            detail: "Disk önbelleğini boşaltır. Boş RAM artar ama uygulamalar bir süre yavaşlar"
            Toggle { checked: root.s.showDropCaches; Accessible.name: "RAM temizle düğmesini göster"; onClicked: Backend.set("showDropCaches", checked) }
        }
    }

    Heading { text: "Güncellemeler" }
    Panel {
        SettingRow {
            title: "Güncelleme biçimi"
            detail: root.s.updateMode === "selected"
                ? "Sürücüler sayfasında paketleri tek tek atlayabilirsin. Dikkat: bu, Arch tabanlı sistemleri bozabilir"
                : "Bütün paketler birlikte güncellenir"
            Segmented {
                current: root.s.updateMode
                options: [{ value: "full", text: "Tam sistem" }, { value: "selected", text: "Seçtiklerim" }]
                onPicked: v => Backend.set("updateMode", v)
            }
        }
    }
    Notice { text: "\"RAM temizle\" düğmesi henüz eklenmedi, seçimin kaydedilir." }
}
