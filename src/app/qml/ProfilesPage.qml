import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import VictusKontrol

PageFrame {
    id: root
    readonly property var profiles: Backend.settings.profiles
    readonly property int active: Backend.activeProfile
    property int selected: -1
    readonly property var p: profiles[selected] ?? null
    title: "Profiller"

    Component.onCompleted: selected = active
    function change(key, value) { Backend.setProfile(selected, key, value); }
    function summary(p) {
        const parts = [];
        if (p.power)
            parts.push({ "low-power": "Sessiz", "balanced": "Dengeli", "performance": "Performans" }[p.power]);
        if (p.fan)
            parts.push({ auto: "fan otomatik", fixed: "fan " + p.fanRpm, curve: "fan eğri", max: "fan tam hız" }[p.fan]);
        if (p.light)
            parts.push(p.light === "on" ? "ışık açık" : "ışık kapalı");
        if (p.watts >= 0)
            parts.push(p.watts > 0 ? p.watts + " W" : "sınırsız");
        if (!parts.length)
            return "Hiçbir şeyi değiştirmiyor";
        const text = parts.join(", ");
        return text.charAt(0).toLocaleUpperCase(Qt.locale("tr_TR")) + text.slice(1);
    }

    Notice {
        text: Backend.serviceRunning ? "" : "Servis çalışmıyor. Seçimlerin kaydedilir ama uygulanmaz."
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 16
        Txt {
            Layout.fillWidth: true
            color: Theme.muted
            wrapMode: Text.WordWrap
            text: "Tıklayınca o profile geçilir. Saatin yanındaki simgeye sağ tıklayarak da geçebilirsin."
        }
        TextButton {
            objectName: "addProfile"
            text: "Yeni profil"
            enabled: root.profiles.length < 6
            Tip { visible: parent.hovered; text: "Şu anki ayarlarını yeni bir profile kaydeder" }
            onClicked: root.selected = Backend.addProfile()
        }
    }
    GridLayout {
        Layout.fillWidth: true
        columns: root.wide ? 3 : 1
        columnSpacing: 12
        rowSpacing: 12
        uniformCellWidths: true
        Repeater {
            model: root.profiles.length // not the list itself, or every change would replace the buttons
            T.AbstractButton {
                id: card
                required property int index
                readonly property var profile: root.profiles[index] ?? { name: "", watts: -1 }
                readonly property bool on: root.active === index
                objectName: "profile-" + index
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                implicitHeight: 64
                hoverEnabled: true
                text: profile.name
                Accessible.role: Accessible.RadioButton
                Accessible.name: text + ", " + root.summary(profile)
                Accessible.checked: on
                onClicked: {
                    root.selected = index;
                    Backend.applyProfile(index);
                }
                background: Rectangle {
                    radius: 14
                    color: card.on ? Theme.accent : card.hovered ? Theme.raised : Theme.panel
                    border.width: card.visualFocus || root.selected === card.index ? 2 : 0
                    border.color: card.visualFocus ? Theme.text : card.on ? Theme.accent : Theme.line
                }
                contentItem: Item {
                    ColumnLayout {
                        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter; margins: 16 }
                        spacing: 2
                        Txt { Layout.fillWidth: true; text: card.text; font.weight: Font.DemiBold; color: card.on ? Theme.ink : Theme.text }
                        Txt { Layout.fillWidth: true; text: root.summary(card.profile); size: Theme.small; color: card.on ? Theme.ink : Theme.muted }
                    }
                }
            }
        }
    }

    Txt {
        visible: root.p === null
        Layout.fillWidth: true
        color: Theme.muted
        text: root.profiles.length ? "İçeriğini değiştirmek için bir profil seç." : "Hiç profil yok. \"Yeni profil\" şu anki ayarlarını kaydeder."
    }
    Columns {
        visible: root.p !== null
        wide: root.wide
        Panel {
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            RowLayout {
                Layout.fillWidth: true
                spacing: 12
                T.TextField {
                    id: nameBox
                    objectName: "profileName"
                    Layout.fillWidth: true
                    implicitHeight: 34
                    leftPadding: 12
                    rightPadding: 12
                    verticalAlignment: TextInput.AlignVCenter
                    text: root.p?.name ?? ""
                    maximumLength: 30
                    color: Theme.text
                    selectionColor: Theme.accent
                    selectedTextColor: Theme.ink
                    font { family: Application.font.family; pixelSize: Theme.body; weight: Font.DemiBold }
                    Accessible.name: "Profilin adı"
                    onEditingFinished: {
                        if (root.p && text.trim() && text.trim() !== root.p.name)
                            root.change("name", text.trim());
                        text = Qt.binding(() => root.p?.name ?? "");
                    }
                    background: Rectangle {
                        radius: 9
                        color: Theme.ink
                        border.width: nameBox.activeFocus ? 2 : 1
                        border.color: nameBox.activeFocus ? Theme.accent : Theme.line
                    }
                }
                TextButton {
                    id: remove
                    property bool sure: false
                    objectName: "removeProfile"
                    text: sure ? "Silinsin mi?" : "Sil"
                    Accessible.name: "Profili sil"
                    onClicked: {
                        if (!sure) {
                            sure = true;
                            return;
                        }
                        sure = false;
                        const gone = root.selected;
                        root.selected = -1;
                        Backend.removeProfile(gone);
                    }
                    Timer { running: remove.sure; interval: 4000; onTriggered: remove.sure = false }
                }
            }
            SettingRow {
                title: "Güç modu"
                Segmented {
                    objectName: "profilePower"
                    current: root.p?.power
                    options: [
                        { value: "", text: "Değiştirme" }, { value: "low-power", text: "Sessiz" },
                        { value: "balanced", text: "Dengeli" }, { value: "performance", text: "Performans" }
                    ]
                    onPicked: v => root.change("power", v)
                }
            }
            SettingRow {
                title: "Fanlar"
                Segmented {
                    objectName: "profileFan"
                    current: root.p?.fan
                    options: [
                        { value: "", text: "Değiştirme" }, { value: "auto", text: "Otomatik" }, { value: "fixed", text: "Sabit" },
                        { value: "curve", text: "Eğri" }, { value: "max", text: "Tam hız" }
                    ]
                    onPicked: v => root.change("fan", v)
                }
            }
            SettingRow {
                visible: root.p?.fan === "fixed"
                title: "Devir"
                Stepper { label: "Fan devri"; value: root.p?.fanRpm ?? 0; from: 2000; to: 5800; step: 100; onPicked: v => root.change("fanRpm", v) }
            }
            SettingRow {
                title: "İşlemci güç sınırı"
                Segmented {
                    objectName: "profileLimit"
                    current: Math.min(1, root.p?.watts ?? -1)
                    options: [{ value: -1, text: "Değiştirme" }, { value: 0, text: "Yok" }, { value: 1, text: "Sınırla" }]
                    onPicked: v => root.change("watts", v === 1 ? 45 : v)
                }
            }
            SettingRow {
                visible: (root.p?.watts ?? -1) > 0
                title: "En çok"
                Stepper { label: "İşlemci sınırı"; value: root.p?.watts ?? 0; from: 15; to: 55; step: 5; format: v => v + " W"; onPicked: v => root.change("watts", v) }
            }
        }
        Panel {
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            SettingRow {
                title: "Klavye ışığı"
                Segmented {
                    objectName: "profileLight"
                    current: root.p?.light
                    options: [{ value: "", text: "Değiştirme" }, { value: "off", text: "Kapalı" }, { value: "on", text: "Açık" }]
                    onPicked: v => root.change("light", v)
                }
            }
            SettingRow {
                visible: root.p?.light === "on"
                title: "Parlaklık"
                Stepper { label: "Klavye parlaklığı"; value: root.p?.brightness ?? 0; from: 10; to: 100; step: 10; format: v => "%" + v; onPicked: v => root.change("brightness", v) }
            }
            SettingRow {
                visible: root.p?.light === "on"
                title: "Efekt"
                Segmented {
                    current: root.p?.effect
                    options: [
                        { value: "none", text: "Sabit" }, { value: "breathe", text: "Yanıp sönme" },
                        { value: "cycle", text: "Renk geçişi" }, { value: "temperature", text: "Sıcaklık" }
                    ]
                    onPicked: v => root.change("effect", v)
                }
            }
            ColorPicker {
                visible: root.p?.light === "on"
                Layout.fillWidth: true
                current: root.p?.color ?? "white"
                onPicked: c => root.change("color", c)
            }
        }
    }
}
