import QtQuick
import VictusKontrol

PageFrame {
    id: root
    readonly property var v: Backend.versions
    title: "Sürücüler"
    Txt { text: root.v.model || "–"; color: Theme.muted }
    Panel {
        SettingRow { title: "NVIDIA sürücüsü"; Txt { text: root.v.nvidia || "–" } }
        SettingRow { title: "Mesa"; detail: "Intel grafik sürücüsü"; Txt { text: root.v.mesa || "–" } }
        SettingRow { title: "Linux çekirdeği"; Txt { text: root.v.kernel || "–" } }
        SettingRow { title: "BIOS"; detail: root.v.biosDate || ""; Txt { text: root.v.bios || "–" } }
        SettingRow { title: "Fan servisi"; Txt { text: Backend.serviceRunning ? "Çalışıyor" : "Kurulu değil veya durmuş" } }
    }
    Notice { text: "Güncelleme denetimi henüz eklenmedi." }
}
