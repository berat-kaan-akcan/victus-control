import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var use: Backend.gpuUse
    readonly property bool known: use.present === true
    readonly property var wakers: use.wakers ?? []
    readonly property var holders: use.holders ?? []
    readonly property var apps: holders.filter(h => !h.system)
    readonly property var parts: holders.filter(h => h.system)
    readonly property int wakeCount: wakers.reduce((sum, w) => sum + w.count, 0)
    // The lists share what the page has left and scroll by themselves.
    readonly property real listHeight: wide ? Math.max(150, space - facts.height - 150) : Infinity
    readonly property real rightHeight: wide ? Math.max(60, (space - facts.height - 340) / 2) : Infinity

    function clock(t) {
        const d = new Date(t * 1000), today = new Date();
        return d.toLocaleString(Qt.locale("tr_TR"), d.toDateString() === today.toDateString() ? "HH:mm" : "d MMMM HH:mm");
    }

    title: "Ekran kartı"
    Component.onCompleted: Backend.refreshGpuUse()
    Timer { interval: 3000; repeat: true; running: Backend.active; onTriggered: Backend.refreshGpuUse() }

    Notice {
        problem: true
        text: !Backend.serviceRunning ? "Servis çalışmıyor, kartı kimin uyandırdığı izlenemiyor."
            : root.use.present === false ? "NVIDIA ekran kartı bulunamadı."
            : root.use.watching === false ? "Çekirdek, kartı kimin açtığını bildirmiyor. Uyandıranlar listesi eksik kalır." : ""
    }
    GridLayout {
        id: facts
        Layout.fillWidth: true
        columns: root.wide ? 3 : 1
        columnSpacing: 24
        rowSpacing: 20
        uniformCellWidths: true
        Fact {
            figureSize: 28
            title: "NVIDIA kartı şu an"
            value: !root.known ? "–" : root.use.asleep ? "Uyuyor" : "Uyanık"
            detail: !root.known ? "" : root.use.since ? root.use.sinceText + " süredir" : root.use.asleep ? "Güç harcamıyor" : ""
        }
        Fact {
            figureSize: 28
            title: "Bilgisayar açıldığından beri"
            value: root.use.awakeShare === undefined ? "–" : "%" + root.use.awakeShare + " uyanık"
            detail: root.known ? root.use.awakeText + " uyanık, " + root.use.asleepText + " uykuda" : ""
        }
        Fact {
            objectName: "wakeCount"
            figureSize: 28
            title: "Uyandırılma"
            value: root.known ? root.wakeCount + " kez" : "–"
            detail: root.use.started ? "Kaydın başı: " + root.clock(root.use.started) : ""
        }
    }

    component Entry: RowLayout {
        id: entry
        property string name
        property string detail
        property string figure
        property string app // can be moved to the Intel card
        property bool intel: false
        Layout.fillWidth: true
        spacing: 12
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2
            Txt { Layout.fillWidth: true; text: entry.name }
            Txt { Layout.fillWidth: true; visible: text.length > 0; text: entry.detail; size: Theme.small; color: Theme.muted; wrapMode: Text.WordWrap }
        }
        Txt { visible: text.length > 0; text: entry.figure; font.weight: Font.DemiBold }
        TextButton {
            objectName: "intel-" + entry.app
            visible: entry.app.length > 0 && !entry.intel
            text: "Intel kullansın"
            Accessible.name: entry.name + " Intel kartını kullansın"
            onClicked: Backend.useIntel(entry.app, true)
        }
    }
    component Heading: ColumnLayout {
        id: heading
        property string text
        property string detail
        Layout.fillWidth: true
        spacing: 4
        Txt { text: heading.text; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
        Txt { Layout.fillWidth: true; text: heading.detail; size: Theme.small; color: Theme.muted; wrapMode: Text.WordWrap }
    }
    Columns {
        wide: root.wide
        visible: root.known
        Panel {
            Layout.preferredWidth: 1
            Layout.fillHeight: true
            Heading {
                text: "Kartı uyandıranlar"
                detail: "Pencere kapalıyken de kaydedilir. Bilgisayar ya da servis yeniden başlayınca sıfırlanır"
            }
            Txt { visible: root.wakers.length === 0; Layout.fillWidth: true; text: "Kayıt başladığından beri kimse uyandırmadı."; wrapMode: Text.WordWrap }
            Scroller {
                maxHeight: root.listHeight
                Repeater {
                    model: root.wakers
                    Entry {
                        required property var modelData
                        objectName: "waker-" + modelData.program
                        name: modelData.name
                        figure: modelData.count + " kez"
                        app: modelData.id
                        intel: modelData.intel
                        detail: "Son: " + root.clock(modelData.last) + ", toplam " + modelData.time + " uyanık"
                            + (modelData.program ? "" : ". Kart açılmadan uyandı: açık tutan bir program ya da lspci gibi donanımı tarayan bir araç")
                    }
                }
            }
            Item { Layout.fillHeight: true }
        }
        Stack {
            Layout.fillHeight: true
            Panel {
                Heading {
                    text: "Şu an açık tutanlar"
                    detail: "Açık tutmak kartın uyumasını engellemez. Program karta iş verirse kart uyanır"
                }
                Txt { visible: root.apps.length === 0; Layout.fillWidth: true; text: "Hiçbir uygulama kartı açık tutmuyor."; wrapMode: Text.WordWrap }
                Scroller {
                    maxHeight: root.rightHeight
                    Repeater {
                        model: root.apps
                        Entry {
                            required property var modelData
                            objectName: "holder-" + modelData.program
                            name: modelData.name
                            app: modelData.id
                            intel: modelData.intel
                        }
                    }
                }
                Txt {
                    visible: root.parts.length > 0
                    Layout.fillWidth: true
                    size: Theme.small
                    color: Theme.muted
                    wrapMode: Text.WordWrap
                    text: "Sistemin parçaları: " + root.parts.map(p => p.name).join(", ")
                }
            }
            Panel {
                Layout.fillHeight: true
                Heading {
                    text: "Yalnızca Intel kullananlar"
                    detail: Backend.intelApps.length ? "Menüden, panelden ya da bir bağlantıyla açılınca geçerlidir. Oyunlarda ve 3B programlarda kullanma, çok yavaşlarlar"
                        : "Listelerdeki bir uygulamada \"Intel kullansın\"a basarsan NVIDIA kartını açmaz, kart onun yüzünden uyanmaz"
                }
                Scroller {
                    maxHeight: root.rightHeight
                    Repeater {
                        model: Backend.intelApps
                        RowLayout {
                            id: chosen
                            required property var modelData
                            objectName: "chosen-" + modelData.id
                            Layout.fillWidth: true
                            spacing: 12
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Txt { Layout.fillWidth: true; text: chosen.modelData.name }
                                Txt {
                                    Layout.fillWidth: true
                                    visible: chosen.modelData.restart
                                    text: "Bütün pencerelerini kapatıp yeniden açınca geçerli olur"
                                    size: Theme.small
                                    color: Theme.warning
                                    wrapMode: Text.WordWrap
                                }
                            }
                            TextButton {
                                objectName: "nvidia-" + chosen.modelData.id
                                text: "Geri al"
                                Accessible.name: chosen.modelData.name + " için geri al"
                                onClicked: Backend.useIntel(chosen.modelData.id, false)
                            }
                        }
                    }
                }
                Item { Layout.fillHeight: true }
            }
        }
    }
}
