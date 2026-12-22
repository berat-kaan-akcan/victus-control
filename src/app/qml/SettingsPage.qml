import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var s: Backend.settings
    title: "Ayarlar"

    component Heading: Txt { Layout.fillWidth: true; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }

    Columns {
        wide: root.wide
        Stack {
            Panel {
                Heading { text: "Saatin yanındaki simge" }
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
            Panel {
                Heading { text: "Fan güvenliği" }
                SettingRow {
                    title: "Fan servisi çökerse"
Segmented {
                        current: root.s.fanFailsafe
                        options: [{ value: "auto", text: "Otomatiğe dön" }, { value: "max", text: "Tam hıza çık" }]
                        onPicked: v => Backend.set("fanFailsafe", v)
                    }
                }
                SettingRow {
                    title: "İşlemcide tam fan"
                    Stepper { label: "İşlemci sınırı"; value: root.s.cpuMaxTemp; from: 80; to: 95; format: v => v + " °C"; onPicked: v => Backend.set("cpuMaxTemp", v) }
                }
                SettingRow {
                    title: "Ekran kartında tam fan"
                    Stepper { label: "Ekran kartı sınırı"; value: root.s.gpuMaxTemp; from: 70; to: 87; format: v => v + " °C"; onPicked: v => Backend.set("gpuMaxTemp", v) }
                }
            }
            Panel {
                SettingRow {
                    title: "Güncelleme biçimi"
                    detail: root.s.updateMode === "selected"
                        ? "Paket atlayabilirsin. Dikkat: Arch tabanlı sistemleri bozabilir"
                        : "Bütün paketler birlikte güncellenir"
                    Segmented {
                        current: root.s.updateMode
                        options: [{ value: "full", text: "Tam sistem" }, { value: "selected", text: "Seçtiklerim" }]
                        onPicked: v => Backend.set("updateMode", v)
                    }
                }
            }
        }
        Stack {
            ChargeSettings { heading: "Pil" }
            Panel {
                Heading { text: "Bellek" }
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
                    detail: "Uygulamaları bir süre yavaşlatır. Düğme henüz eklenmedi"
                    Toggle { checked: root.s.showDropCaches; Accessible.name: "RAM temizle düğmesini göster"; onClicked: Backend.set("showDropCaches", checked) }
                }
            }
        }
    }
}
