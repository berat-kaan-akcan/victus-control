import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var s: Backend.settings
    title: "Klavye"

    Notice {
        text: !Backend.serviceRunning ? "Servis çalışmıyor. Seçimlerin kaydedilir ama klavyeye uygulanmaz."
            : Backend.service.keyboard !== true ? "Klavye sürücüsü yüklü değil. victus-kontrol-dkms paketini kurup bilgisayarı yeniden başlat." : ""
    }
    KeyboardPreview {
        Layout.fillWidth: true
        Layout.maximumWidth: 620
        Layout.alignment: Qt.AlignHCenter
        light: root.s.keyboardColor
        level: root.s.keyboardOn ? root.s.keyboardBrightness / 100 : 0
    }
    Panel {
        SettingRow {
            title: "Klavye ışığı"
            detail: "Seçimin bilgisayar açılınca geri gelir"
            Toggle {
                objectName: "keyboardToggle"
                checked: root.s.keyboardOn
                Accessible.name: "Klavye ışığı"
                onClicked: Backend.set("keyboardOn", checked)
            }
        }
        SettingRow {
            title: "Parlaklık"
            enabled: root.s.keyboardOn
            Stepper {
                label: "Klavye parlaklığı"
                value: root.s.keyboardBrightness
                from: 10
                to: 100
                step: 10
                format: v => "%" + v
                onPicked: v => Backend.set("keyboardBrightness", v)
            }
        }
    }
    Panel {
        enabled: root.s.keyboardOn
        opacity: enabled ? 1 : 0.5
        Txt { Layout.fillWidth: true; text: "Renk"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
        ColorPicker {
            Layout.fillWidth: true
            current: root.s.keyboardColor
            onPicked: c => Backend.set("keyboardColor", c)
        }
    }
}
