import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var now: Backend.now
    readonly property real largest: Backend.apps.length > 0 ? Math.max(1, Backend.apps[0].ram + Backend.apps[0].swap) : 1
    title: "Bellek"

    component Key: Row {
        property alias color: swatch.color
        property alias text: label.text
        spacing: 6
        Rectangle { id: swatch; width: 12; height: 12; radius: 3; anchors.verticalCenter: parent.verticalCenter }
        Txt { id: label; size: Theme.small; color: Theme.muted }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: 32
        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.alignment: Qt.AlignTop
            spacing: 10
            Fact { title: "Kullanılan RAM"; value: Theme.size(root.now.memUsed); detail: Theme.size(root.now.memTotal) + " içinden" }
            Meter { share: (root.now.memUsed ?? 0) / (root.now.memTotal ?? 1) }
        }
        Fact { title: "Takas"; value: Theme.size(root.now.swapUsed); detail: "RAM'e sığmayıp sıkıştırılan veya diske taşınan" }
    }
    Panel {
        RowLayout {
            Layout.fillWidth: true
            spacing: 16
            Txt { Layout.fillWidth: true; text: "En çok yer kaplayan uygulamalar"; font.weight: Font.DemiBold }
            Key { color: Theme.accent; text: "RAM" }
            Key { color: Theme.swap; text: "Takas" }
        }
        Txt { visible: Backend.apps.length === 0; text: "Uygulama bilgisi okunamadı."; color: Theme.muted }
        Repeater {
            model: Backend.apps
            ColumnLayout {
                id: row
                required property var modelData
                Layout.fillWidth: true
                spacing: 6
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 16
                    Txt { Layout.fillWidth: true; text: row.modelData.name }
                    Txt {
                        text: Theme.size(row.modelData.ram) + " RAM, " + Theme.size(row.modelData.swap) + " takas"
                        size: Theme.small
                        color: Theme.muted
                    }
                }
                Item {
                    id: bar
                    Layout.fillWidth: true
                    implicitHeight: 8
                    Rectangle {
                        id: ram
                        width: Math.max(2, bar.width * row.modelData.ram / root.largest)
                        height: parent.height
                        radius: 3
                        color: Theme.accent
                    }
                    Rectangle {
                        x: ram.width + 2
                        width: Math.max(0, Math.min(bar.width - x, bar.width * row.modelData.swap / root.largest))
                        height: parent.height
                        radius: 3
                        color: Theme.swap
                    }
                }
            }
        }
    }
    Notice { text: "Uygulama kapatma ve sınır koyma henüz eklenmedi." }
}
