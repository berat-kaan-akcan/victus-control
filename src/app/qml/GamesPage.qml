import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var s: Backend.settings
    readonly property string game: Backend.game.game ?? ""
    readonly property string fans: Backend.service.gameFans ?? ""
    readonly property var open: Backend.apps.filter(a => a.running && !s.gameApps.includes(a.name) && !s.notGames.includes(a.name)).map(a => a.name)
    property bool adding: false
    title: "Oyun modu"

    component Option: SettingRow {
        id: option
        required property string key
        Toggle {
            objectName: option.key
            checked: root.s[option.key]
            Accessible.name: option.title
            onClicked: Backend.set(option.key, checked)
        }
    }
    component AppRow: RowLayout {
        id: app
        property string name
        property string detail
        property string action
        property string answer
        Layout.fillWidth: true
        spacing: 16
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Txt { Layout.fillWidth: true; text: app.name }
            Txt { Layout.fillWidth: true; visible: text.length > 0; text: app.detail; size: Theme.small; color: Theme.muted; wrapMode: Text.WordWrap }
        }
        TextButton {
            objectName: app.answer + "-" + app.name
            text: app.action
            Accessible.name: app.name + ", " + app.action
            onClicked: Backend.countAsGame(app.name, app.answer)
        }
    }

    Columns {
        wide: root.wide
        Stack {
            Panel {
                Option { key: "gameMode"; title: "Oyun açılınca kendiliğinden geç"; detail: "Oyun kapanınca her şey önceki haline döner" }
            }
            Panel {
                visible: root.s.gameMode && root.game.length > 0
                AppRow {
                    name: root.game
                    detail: {
                        const done = [];
                        if (Backend.game.performance)
                            done.push("performans modu");
                        if (root.fans)
                            done.push({ "fixed": "fanlar sabit devirde", "curve": "fanlar eğriyle", "max": "fanlar tam hızda" }[root.fans]);
                        return "Şu an açık" + (done.length ? ": " + done.join(", ") : ", ayarlar değişmedi");
                    }
                    action: "Oyun sayma"
                    answer: "no"
                }
            }
            Panel {
                enabled: root.s.gameMode
                Option { key: "gamePerformance"; title: "Performans moduna geç" }
                SettingRow {
                    title: "Fanlar"
                    detail: ({
                        "keep": "Fan ayarın olduğu gibi kalır",
                        "fixed": "Fanlar sayfasında seçtiğin devirde döner",
                        "curve": "Fanlar sayfasındaki eğriye göre döner",
                        "max": "En serin ama en gürültülü seçenek"
                    })[root.s.gameFan]
                    Segmented {
                        objectName: "gameFans"
                        current: root.s.gameFan
                        options: [
                            { value: "keep", text: "Değiştirme" },
                            { value: "fixed", text: "Sabit" },
                            { value: "curve", text: "Eğri" },
                            { value: "max", text: "Tam hız" }
                        ]
                        onPicked: v => Backend.set("gameFan", v)
                    }
                }
                Option { key: "gameOnBattery"; title: "Pilde de geç"; detail: "Kapalıyken pilde oynarsan hiçbir şey değişmez, pil daha uzun gider" }
                Option { key: "gameNotify"; title: "Geçince bildirim göster" }
            }
        }
        Panel {
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            enabled: root.s.gameMode
            RowLayout {
                id: head
                Layout.fillWidth: true
                spacing: 16
                Txt { Layout.fillWidth: true; text: "Oyun sayılanlar"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
                TextButton { objectName: "addGame"; text: root.adding ? "Bitti" : "Uygulama ekle"; onClicked: root.adding = !root.adding }
            }
            Txt {
                id: explanation
                Layout.fillWidth: true
                color: Theme.muted
                wrapMode: Text.WordWrap
                text: "Steam, Lutris, Heroic, Prism Launcher ve Wine ile açılan oyunlar ile oyun kategorisindeki uygulamalar kendiliğinden tanınır."
            }
            Scroller {
                maxHeight: root.wide ? Math.max(120, root.space - 60 - head.height - explanation.height) : Infinity
                Repeater {
                    model: root.s.gameApps
                    AppRow { required property string modelData; name: modelData; detail: "Sen ekledin"; action: "Kaldır"; answer: "auto" }
                }
                Repeater {
                    model: root.s.notGames
                    AppRow { required property string modelData; name: modelData; detail: "Oyun sayılmıyor"; action: "Kaldır"; answer: "auto" }
                }
                Txt {
                    Layout.fillWidth: true
                    visible: root.adding
                    Layout.topMargin: 8
                    wrapMode: Text.WordWrap
                    text: root.open.length ? "Şu an açık olanlar" : "Eklenecek açık uygulama yok. Oyunu aç, sonra buraya dön."
                    color: Theme.muted
                }
                Repeater {
                    model: root.adding ? root.open.length : 0 // not the list itself, or every reading would replace the buttons
                    AppRow { required property int index; name: root.open[index] ?? ""; action: "Oyun say"; answer: "yes" }
                }
            }
        }
    }
}
