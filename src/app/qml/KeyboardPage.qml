import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    title: "Klavye"
    Panel {
        padding: 28
        Icon { name: "keyboard"; implicitWidth: 44; implicitHeight: 44; color: Theme.accent }
        Txt {
            Layout.fillWidth: true
            text: "Klavye ışığının sürücüsü henüz kurulu değil"
            size: Theme.title
            wrapMode: Text.WordWrap
        }
        Txt {
            Layout.fillWidth: true
            Layout.maximumWidth: 620
            color: Theme.muted
            wrapMode: Text.WordWrap
            text: "Sürücü eklenince ışığı açıp kapatma ve parlaklık burada olacak. Klavyen renkliyse renk seçimi ve hareketli efektler de eklenecek."
        }
    }
}
