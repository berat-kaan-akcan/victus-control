import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var now: Backend.now
    readonly property var statusNames: ({
        "Full": "Dolu", "Charging": "Şarj oluyor", "Discharging": "Pilden çalışıyor", "Not charging": "Fişte, şarj olmuyor"
    })
    title: "Pil"
    RowLayout {
        Layout.fillWidth: true
        spacing: 32
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            spacing: 10
            Fact { title: "Doluluk"; value: Theme.percent(root.now.batteryPercent); detail: root.statusNames[root.now.batteryStatus] ?? "" }
            Meter { share: (root.now.batteryPercent ?? 0) / 100 }
        }
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            spacing: 10
            Fact { title: "Pil sağlığı"; value: Theme.percent(root.now.batteryHealth); detail: "Yeni hâline göre kapasite" }
            Meter { share: (root.now.batteryHealth ?? 0) / 100 }
        }
    }
    Notice {
        text: {
            const s = Backend.settings, percent = root.now.batteryPercent;
            if (!Backend.serviceRunning)
                return "Servis çalışmıyor. Seçimlerin kaydedilir ama uygulanmaz.";
            if (Backend.service.charge === "missing")
                return "Pil sürücüsü yüklü değil. victus-kontrol-dkms paketini kurup bilgisayarı yeniden başlat.";
            if (Backend.service.charge !== "paused")
                return "";
            if (percent > s.chargeStop)
                return "Şarj durduruldu. Pil fişteyken boşalmaz, %" + s.chargeStop + " sınırına inmesi için bir kere fişten çekip kullan.";
            return "Şarj durduruldu. Pil %" + s.chargeStart + " olunca yeniden başlar.";
        }
    }
    ChargeSettings {}
}
