import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var now: Backend.now
    readonly property var past: Backend.batteryHistory
    readonly property var health: past.health ?? []
    readonly property bool discharging: now.batteryStatus === "Discharging"
    readonly property bool charging: now.batteryStatus === "Charging"
    readonly property var statusNames: ({
        "Full": "Dolu", "Charging": "Şarj oluyor", "Discharging": "Pilden çalışıyor", "Not charging": "Fişte, şarj olmuyor"
    })
    property string shown: "day"

    function decimal(value) { return value.toLocaleString(Qt.locale("tr_TR"), "f", 1); }
    function watts(value) { return value === undefined ? "–" : decimal(value) + " W"; }

    title: "Pil"

    GridLayout {
        id: facts
        Layout.fillWidth: true
        columns: root.wide ? 4 : 2
        columnSpacing: 24
        rowSpacing: 20
        uniformCellWidths: true
        component Figure: Fact { figureSize: 28 }
        Figure {
            title: "Doluluk"
            value: Theme.percent(root.now.batteryPercent)
            detail: root.statusNames[root.now.batteryStatus] ?? ""
        }
        Figure {
            objectName: "timeLeft"
            title: root.discharging ? "Kalan süre" : root.charging ? "Sınıra kadar" : "Fişten çekersen"
            value: (root.discharging || root.charging ? root.now.batteryTime : root.now.batteryTypicalTime) ?? "–"
            detail: (root.discharging || root.charging) && root.now.batteryTime === undefined ? "Hesaplanıyor"
                : root.discharging ? "Son dakikaların tüketimiyle"
                : root.charging ? "%" + (Backend.settings.chargeLimitEnabled ? Backend.settings.chargeStop : 100) + " olunca şarj durur"
                : root.now.batteryTypicalTime ? "Ortalama tüketiminle" : "Pilde kullandıkça hesaplanır"
        }
        Figure {
            readonly property bool flowing: root.discharging || root.charging
            title: root.charging ? "Şarj gücü" : root.discharging ? "Tüketim" : "Pildeki tüketimin"
            value: root.watts(flowing ? root.now.batteryWatts : root.now.batteryTypicalWatts)
            detail: !flowing ? "Son 7 günün ortalaması"
                : root.now.batteryTypicalWatts === undefined ? "" : "Pilde ortalaman " + root.watts(root.now.batteryTypicalWatts)
        }
        Figure {
            title: "Pil sağlığı"
            value: Theme.percent(root.now.batteryHealth)
            detail: root.now.batteryDesignWh === undefined || root.now.batteryFullWh === undefined ? "Yeni hâline göre kapasite"
                : root.decimal(root.now.batteryFullWh) + " Wh, yeniyken " + root.decimal(root.now.batteryDesignWh)
        }
    }
    Notice {
        text: {
            const s = Backend.settings, percent = root.now.batteryPercent;
            if (!Backend.serviceRunning)
                return "Servis çalışmıyor. Seçimlerin kaydedilir ama uygulanmaz.";
            if (Backend.service.charge === "missing")
                return "Pil sürücüsü yüklü değil. victus-kontrol-dkms paketini kurup bilgisayarı yeniden başlat.";
            if (Backend.service.charge !== "paused" || root.discharging || root.charging)
                return "";
            if (percent > s.chargeStop)
                return "Şarj durduruldu. Pil fişteyken boşalmaz, %" + s.chargeStop + " sınırına inmesi için bir kere fişten çekip kullan.";
            return "Şarj durduruldu. Pil %" + s.chargeStart + " olunca yeniden başlar.";
        }
    }
    Panel {
        id: charge
        RowLayout {
            id: chargeHead
            Layout.fillWidth: true
            spacing: 12
            Txt { text: "Doluluk geçmişi"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
            Rectangle { visible: root.wide; implicitWidth: 14; implicitHeight: 14; radius: 3; color: Qt.alpha(Theme.accent, 0.25) }
            Txt { visible: root.wide; Layout.fillWidth: true; text: "Şarj olurken"; size: Theme.small; color: Theme.muted }
            Item { visible: !root.wide; Layout.fillWidth: true }
            Segmented {
                itemHeight: 30
                current: root.shown
                options: [{ value: "day", text: "24 saat" }, { value: "week", text: "7 gün" }]
                onPicked: value => root.shown = value
            }
        }
        TimeChart {
            objectName: "chargeChart"
            Layout.fillWidth: true
            // Takes what the rest of the page leaves over.
            Layout.preferredHeight: root.wide ? Math.max(110, Math.min(230, root.space - facts.height - below.height - chargeHead.height - 86)) : 180
            visible: points.length > 0
            points: root.past[root.shown] ?? []
            to: root.past.now ?? 1
            from: to - (root.shown === "day" ? 1 : 7) * 86400
            showRises: true
            Accessible.name: "Doluluk geçmişi, " + (root.shown === "day" ? "son 24 saat" : "son 7 gün")
        }
        Txt {
            visible: (root.past[root.shown] ?? []).length === 0
            Layout.fillWidth: true
            text: "Henüz kayıt yok. Geçmişi sistemin pil servisi (UPower) tutar."
            color: Theme.muted
            wrapMode: Text.WordWrap
        }
    }
    Columns {
        id: below
        wide: root.wide
        ChargeSettings { Layout.preferredWidth: 1; Layout.alignment: Qt.AlignTop }
        Panel {
            Layout.preferredWidth: 1
            Layout.fillHeight: true
            spacing: 8
            Txt { text: "Sağlık geçmişi"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
            Txt {
                readonly property var first: root.health[0]
                Layout.fillWidth: true
                size: Theme.small
                color: Theme.muted
                wrapMode: Text.WordWrap
                text: {
                    if (!first)
                        return "Henüz ölçüm yok. Servis günde bir kez kaydeder.";
                    const since = new Date(first.t * 1000).toLocaleDateString(Qt.locale("tr_TR"), "d MMMM yyyy");
                    if (root.health.length < 2)
                        return "Kayıt " + since + " günü %" + root.decimal(first.v) + " ile başladı. Günde bir ölçülür, grafik yarından itibaren burada görünür.";
                    const lost = first.v - root.health[root.health.length - 1].v;
                    return "İlk kayıt " + since + ", %" + root.decimal(first.v) + ". O günden beri "
                        + (Math.abs(lost) < 0.05 ? "değişmedi." : root.decimal(Math.abs(lost)) + (lost > 0 ? " puan azaldı." : " puan arttı."));
                }
            }
            TimeChart {
                objectName: "healthChart"
                visible: root.health.length > 1
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: 90
                Layout.preferredHeight: 90
                points: root.health
                showYear: true
                to: root.health.length ? root.health[root.health.length - 1].t : 1
                from: root.health.length ? Math.min(root.health[0].t, to - 30 * 86400) : 0
                low: Math.max(0, Math.floor((root.health.reduce((least, p) => Math.min(least, p.v), 100) - 5) / 10) * 10)
                Accessible.name: "Pil sağlığı geçmişi"
            }
            Item { Layout.fillHeight: true; visible: root.health.length < 2 }
        }
    }
}
