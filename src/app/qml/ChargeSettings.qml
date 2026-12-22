import QtQuick
import VictusKontrol

Panel {
    id: root
    readonly property var s: Backend.settings
    SettingRow {
        title: "Şarj sınırı"
        detail: "Pil sürekli %100'de beklemez, daha geç yıpranır"
        Toggle {
            checked: root.s.chargeLimitEnabled
            Accessible.name: "Şarj sınırı"
            onClicked: Backend.set("chargeLimitEnabled", checked)
        }
    }
    SettingRow {
        title: "Şarjı durdur"
        enabled: root.s.chargeLimitEnabled
        Stepper {
            label: "Şarjı durdurma sınırı"
            value: root.s.chargeStop
            from: 60
            to: 100
            step: 5
            format: v => "%" + v
            onPicked: v => Backend.set("chargeStop", v)
        }
    }
    SettingRow {
        title: "Yeniden şarja başla"
        enabled: root.s.chargeLimitEnabled
        Stepper {
            label: "Yeniden şarja başlama sınırı"
            value: root.s.chargeStart
            from: root.s.chargeStop - 20
            to: root.s.chargeStop - 2
            format: v => "%" + v
            onPicked: v => Backend.set("chargeStart", v)
        }
    }
    SettingRow {
        title: "BIOS sınırı desteklemezse"
        enabled: root.s.chargeLimitEnabled
        Segmented {
            current: root.s.chargeFallback
            options: [{ value: "notify", text: "\"Fişi çek\" bildirimi" }, { value: "nothing", text: "Hiçbir şey" }]
            onPicked: v => Backend.set("chargeFallback", v)
        }
    }
}
