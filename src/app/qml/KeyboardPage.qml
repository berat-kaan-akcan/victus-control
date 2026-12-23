import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var s: Backend.settings
    readonly property var key: Backend.hotkey
    readonly property bool effect: s.keyboardOn && s.keyboardEffect !== "none"
    readonly property bool paused: effect && Backend.now.plugged === false && !s.keyboardEffectOnBattery
    readonly property bool ownColor: s.keyboardEffect === "none" || s.keyboardEffect === "breathe"
    property real seconds: 0
    title: "Klavye"

    Notice {
        text: !Backend.serviceRunning ? "Servis çalışmıyor. Seçimlerin kaydedilir ama klavyeye uygulanmaz."
            : Backend.service.keyboard !== true ? "Klavye sürücüsü yüklü değil. victus-kontrol-dkms paketini kurup bilgisayarı yeniden başlat." : ""
    }
    Timer {
        readonly property double began: Date.now()
        interval: root.s.keyboardEffect === "breathe" ? 50 : 100
        repeat: true
        running: root.effect && !root.paused && root.visible && Backend.active
        onTriggered: root.seconds = (Date.now() - began) / 1000
    }
    KeyboardPreview {
        objectName: "keyboardPreview"
        Layout.fillWidth: true
        Layout.maximumWidth: 560
        Layout.alignment: Qt.AlignHCenter
        light: {
            root.s; // also works out the colour again when a setting changes
            return Backend.keyboardColorAt(root.seconds);
        }
        moving: root.effect && !root.paused
        level: root.s.keyboardOn ? root.s.keyboardBrightness / 100 : 0
    }
    Columns {
        wide: root.wide
        Stack {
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
                visible: root.ownColor || !root.s.keyboardEffectOnBattery
                enabled: root.s.keyboardOn
                opacity: enabled ? 1 : 0.5
                Txt { Layout.fillWidth: true; text: "Renk"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
                Txt {
                    visible: !root.ownColor
                    Layout.fillWidth: true
                    size: Theme.small
                    color: Theme.muted
                    wrapMode: Text.WordWrap
                    text: "Pildeyken efekt durunca bu renk yanar."
                }
                ColorPicker {
                    Layout.fillWidth: true
                    current: root.s.keyboardColor
                    onPicked: c => Backend.set("keyboardColor", c)
                }
            }
        }
        Stack {
            Panel {
                enabled: root.s.keyboardOn
                opacity: enabled ? 1 : 0.5
                Txt { Layout.fillWidth: true; text: "Efekt"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
                Segmented {
                    options: [
                        { value: "none", text: "Sabit" }, { value: "breathe", text: "Yanıp sönme" },
                        { value: "cycle", text: "Renk geçişi" }, { value: "temperature", text: "Sıcaklık" }
                    ]
                    current: root.s.keyboardEffect
                    onPicked: v => Backend.set("keyboardEffect", v)
                }
                Txt {
                    Layout.fillWidth: true
                    size: Theme.small
                    color: Theme.muted
                    wrapMode: Text.WordWrap
                    text: root.paused ? "Pildeyken efekt durur, ışık seçtiğin renkte sabit yanar."
                        : ({ none: "Işık seçtiğin renkte sabit yanar.",
                             breathe: "Işık seçtiğin renkte yavaşça sönüp yeniden parlar.",
                             cycle: "Renkler sırayla birbirine dönüşür.",
                             temperature: "İşlemci serinken mavi yanar, ısındıkça yeşile, sarıya ve kırmızıya döner." })[root.s.keyboardEffect]
                }
                SettingRow {
                    visible: root.s.keyboardEffect === "breathe" || root.s.keyboardEffect === "cycle"
                    title: "Hız"
                    Segmented {
                        options: [{ value: "slow", text: "Yavaş" }, { value: "normal", text: "Normal" }, { value: "fast", text: "Hızlı" }]
                        current: root.s.keyboardSpeed
                        onPicked: v => Backend.set("keyboardSpeed", v)
                    }
                }
                SettingRow {
                    visible: root.s.keyboardEffect !== "none"
                    title: "Pildeyken de sürsün"
                    detail: "Kapalıyken ışık pilde sabit kalır"
                    Toggle {
                        checked: root.s.keyboardEffectOnBattery
                        Accessible.name: "Efekt pildeyken de sürsün"
                        onClicked: Backend.set("keyboardEffectOnBattery", checked)
                    }
                }
            }
            Panel {
                visible: root.key.action !== undefined
                SettingRow {
                    title: "OMEN tuşu"
                    detail: root.key.other ? "Şu an " + root.key.other + " kullanıyor, seçersen ondan alınır"
                        : ({ _launch: "Victus Kontrol açılır, açıksa öne gelir",
                             power: "Her basışta sıradaki güç moduna geçer",
                             fans: "Tam hıza çıkar, yeniden basınca geri döner" })[root.key.action] ?? "Tuş bir şey yapmaz"
                    Segmented {
                        options: [{ value: "_launch", text: "Uygulama" }, { value: "power", text: "Güç modu" }, { value: "fans", text: "Tam fan" }, { value: "", text: "Kapalı" }]
                        current: root.key.other ? undefined : root.key.action
                        onPicked: v => Backend.setHotkey(v)
                    }
                }
            }
        }
    }
}
