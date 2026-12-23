import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var s: Backend.settings
    readonly property var now: Backend.now
    title: "Uyarılar"

    // A switch, and below it the value it waits for.
    component Warning: Panel {
        id: warning
        property string title
        property string detail
        property string key
        property alias limitTitle: limit.title
        property alias limitDetail: limit.detail
        default property alias control: limit.control
        SettingRow {
            title: warning.title
            detail: warning.detail
            Toggle {
                objectName: warning.key
                checked: root.s[warning.key]
                Accessible.name: warning.title
                onClicked: Backend.set(warning.key, checked)
            }
        }
        SettingRow { id: limit; visible: root.s[warning.key] }
    }

    Txt {
        Layout.fillWidth: true
        color: Theme.muted
        wrapMode: Text.WordWrap
        text: "Seçtiklerin bildirim olarak gelir, bu pencere kapalıyken de. KDE'de \"Rahatsız etmeyin\" açıksa ekranda belirmez."
    }
    Columns {
        wide: root.wide
        Stack {
            Warning {
                key: "warnHot"
                title: "İşlemci çok ısınınca"
                detail: "Kısa süreli ısınmalar sayılmaz, yarım dakika sıcak kalınca haber verir. Soğuyana kadar tekrarlamaz"
                limitTitle: "Sıcaklık"
                limitDetail: root.now.cpuTemp === undefined ? "" : "Şu an " + Theme.dash(root.now.cpuTemp, " °C")
                Stepper { label: "Uyarı sıcaklığı"; value: root.s.warnHotTemp; from: 70; to: 95; step: 5; format: v => v + " °C"; onPicked: v => Backend.set("warnHotTemp", v) }
            }
            Warning {
                key: "warnBattery"
                title: "Pil azalınca"
                detail: "Yalnızca pildeyken, bir kez. KDE'nin kendi düşük pil uyarısından ayrıdır, ondan önce gelir"
                limitTitle: "Doluluk"
                limitDetail: root.now.batteryPercent === undefined ? "" : "Şu an %" + root.now.batteryPercent
                Stepper { label: "Uyarı doluluğu"; value: root.s.warnBatteryPercent; from: 15; to: 50; step: 5; format: v => "%" + v; onPicked: v => Backend.set("warnBatteryPercent", v) }
            }
        }
        Stack {
            Warning {
                key: "warnGpu"
                title: "Ekran kartı boşuna uyanık kalınca"
                detail: "NVIDIA kartı iş yapmadan açık kalınca, açık tutan uygulamalarla birlikte. Karta bağlı ekran varken uyarmaz"
                limitTitle: "Süre"
                limitDetail: root.now.gpuAsleep === undefined ? "" : root.now.gpuAsleep ? "Şu an uyuyor" : "Şu an uyanık"
                Stepper { label: "Uyarı süresi"; value: root.s.warnGpuMinutes; from: 5; to: 60; step: 5; format: v => v + " dakika"; onPicked: v => Backend.set("warnGpuMinutes", v) }
            }
            Warning {
                key: "warnSsd"
                title: "SSD sorun bildirince"
                detail: "Veri hatası, biten yedek alan veya aşırı ısınma olunca. Sağlığı seçtiğin değere inince de haber verir"
                limitTitle: "Kalan sağlık"
                limitDetail: Backend.disks.length ? "Şu an %" + Math.min(...Backend.disks.map(d => d.health)) : ""
                Stepper { label: "Uyarı sağlığı"; value: root.s.warnSsdHealth; from: 5; to: 50; step: 5; format: v => "%" + v; onPicked: v => Backend.set("warnSsdHealth", v) }
            }
        }
    }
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
    }
}
