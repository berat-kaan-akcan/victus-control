import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    property int chosen: 0
    readonly property var disks: Backend.disks
    readonly property var disk: disks[chosen] ?? disks[0] ?? ({})
    readonly property bool known: disk.health !== undefined
    // The sensor is read all the time, but it does not say which of several disks it belongs to.
    readonly property var temp: disks.length > 1 ? disk.temp : Backend.now.nvmeTemp ?? disk.temp

    function whole(value) { return value === undefined ? "–" : value.toLocaleString(Qt.locale("tr_TR"), "f", 0); }
    function bytes(value) {
        if (value === undefined)
            return "–";
        const tb = value / 1e12;
        return tb >= 1 ? tb.toLocaleString(Qt.locale("tr_TR"), "f", 1) + " TB" : whole(value / 1e9) + " GB";
    }

    title: "SSD"

    Segmented {
        visible: root.disks.length > 1
        current: String(root.chosen)
        options: root.disks.map((d, i) => ({ value: String(i), text: d.model }))
        onPicked: value => root.chosen = Number(value)
    }
    Notice {
        problem: true
        text: root.known ? root.disk.problem : Backend.disksRead ? "Diskin sağlık bilgisi okunamadı. Bilgiyi sistemin disk servisi (udisks2) verir, yüklü ve NVMe disk takılı olmalı." : ""
    }
    GridLayout {
        Layout.fillWidth: true
        columns: root.wide ? 4 : 2
        columnSpacing: 24
        rowSpacing: 20
        uniformCellWidths: true
        component Figure: Fact { figureSize: 28 }
        Figure {
            objectName: "diskHealth"
            title: "Sağlık"
            value: Theme.percent(root.disk.health)
            detail: root.known ? "Ömrünün %" + root.disk.used + " kadarı kullanıldı" : ""
        }
        Figure {
            title: "Sıcaklık"
            value: Theme.dash(root.temp, " °C")
            detail: root.disk.warnTemp === undefined ? "" : root.disk.warnTemp + " °C'ye kadar normal"
        }
        Figure {
            title: "Toplam yazılan"
            value: root.bytes(root.disk.written)
            detail: root.known ? "Okunan " + root.bytes(root.disk.read) : ""
        }
        Figure {
            title: "Çalışma süresi"
            value: root.known ? root.whole(root.disk.hours) + " saat" : "–"
            detail: root.known ? root.whole(root.disk.starts) + " kez açıldı" : ""
        }
    }

    component Row: SettingRow {
        id: row
        property string figure
        Txt { text: row.figure; font.weight: Font.DemiBold }
    }
    Columns {
        wide: root.wide
        visible: root.known
        Panel {
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            Txt { text: "Kalan ömür"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
            Meter { share: (root.disk.health ?? 0) / 100 }
            Txt {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: root.disk.hoursLeft === undefined ? "Ne zaman dolacağını söylemek için henüz erken."
                    : "Şimdiye kadarki hızla yaklaşık " + root.whole(Math.round(root.disk.hoursLeft / 1000) * 1000) + " çalışma saati sonra dolar."
            }
            Txt {
                Layout.fillWidth: true
                size: Theme.small
                color: Theme.muted
                wrapMode: Text.WordWrap
                text: "Ömür, üreticinin öngördüğü yazma miktarıdır. Yazdıkça azalır, okumak yıpratmaz. Dolunca disk hemen bozulmaz ama yedeksiz kullanılmamalı."
            }
            Txt {
                Layout.fillWidth: true
                size: Theme.small
                color: Theme.muted
                wrapMode: Text.WordWrap
                text: (root.disk.model ?? "") + ", " + root.bytes(root.disk.size) + ", yazılım " + (root.disk.firmware ?? "–")
            }
        }
        Panel {
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            Row { title: "Veri hatası"; detail: "Diskin düzeltemediği okuma ve yazma hataları"; figure: root.whole(root.disk.mediaErrors) }
            Row {
                title: "Yedek alan"
                detail: "Bozulan bölümlerin yerine geçer" + (root.disk.spareLimit === undefined ? "" : ". %" + root.disk.spareLimit + " altına inmemeli")
                figure: Theme.percent(root.disk.spare)
            }
            Row { title: "Ani kapanma"; detail: "Bilgisayarın düzgün kapanmadan güçsüz kaldığı sayı"; figure: root.whole(root.disk.unsafeShutdowns) }
            Row { title: "Aşırı sıcakta geçen süre"; detail: "Bilgiler 10 dakikada bir yenilenir"; figure: root.whole(root.disk.hotMinutes) + " dk" }
        }
    }
}
