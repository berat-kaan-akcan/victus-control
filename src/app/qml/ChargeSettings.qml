import QtQuick
import QtQuick.Layouts
import VictusKontrol

Panel {
    id: root
    readonly property var s: Backend.settings
    property string heading
    Txt { Layout.fillWidth: true; visible: text.length > 0; text: root.heading; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
    SettingRow {
        title: "Şarj sınırı"
        detail: "Pil daha geç yıpranır. Bilgisayar kapalıyken sınır çalışmaz"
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
}
