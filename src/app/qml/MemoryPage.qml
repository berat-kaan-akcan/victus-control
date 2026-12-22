import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var now: Backend.now
    readonly property int maxLimit: Math.max(512, Math.floor((now.memTotal ?? 16384) / 512) * 512)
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
        id: facts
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
        Fact {
            visible: root.now.ramTemp !== undefined
            title: "RAM sıcaklığı"
            value: Theme.dash(root.now.ramTemp, " °C")
            detail: ((root.now.ramTemps ?? []).length > 1 ? "Modüller " + root.now.ramTemps.map(t => Math.round(t)).join(" ve ") + " °C, " : "") + "85 °C'ye kadar normal"
        }
        Fact { title: "Takas"; value: Theme.size(root.now.swapUsed); detail: "RAM'e sığmayıp sıkıştırılan veya diske taşınan" }
    }
    Panel {
        id: clean
        visible: Backend.settings.showDropCaches
        SettingRow {
            readonly property var done: Backend.cleaning
            title: Theme.size(root.now.memFree) + " boş, " + Theme.size(root.now.memCache) + " disk önbelleği"
            detail: done.after === undefined ? "Önbellek, uygulamalar RAM isteyince kendiliğinden boşalır. Temizlersen programlar bir süre yavaş açılır"
                : done.after > done.before ? Theme.size(done.after - done.before) + " boşaldı: boş RAM " + Theme.size(done.before) + " idi, " + Theme.size(done.after) + " oldu"
                : "Boşaltılacak önbellek kalmamış"
            TextButton {
                objectName: "cleanRam"
                text: Backend.cleaning.busy ? "Temizleniyor" : "RAM temizle"
                enabled: Backend.serviceRunning && !Backend.cleaning.busy
                onClicked: Backend.dropCaches()
            }
        }
    }
    Panel {
        RowLayout {
            id: head
            Layout.fillWidth: true
            spacing: 16
            Txt { Layout.fillWidth: true; text: "En çok yer kaplayan uygulamalar"; font.weight: Font.DemiBold }
            Key { color: Theme.accent; text: "RAM" }
            Key { color: Theme.swap; text: "Takas" }
        }
        Txt { visible: Backend.apps.length === 0; text: "Uygulama bilgisi okunamadı."; color: Theme.muted }
        Scroller {
            maxHeight: root.wide ? Math.max(160, root.space - facts.height - 66 - head.height - (clean.visible ? clean.height + 20 : 0)) : Infinity
            GridLayout {
                Layout.fillWidth: true
                columns: root.wide ? 2 : 1
                columnSpacing: 32
                rowSpacing: 16
                uniformCellWidths: true
                Repeater {
                    model: Backend.apps.length // not the list itself, or every reading would replace the buttons
                    ColumnLayout {
                        id: row
                        Layout.preferredWidth: 1
                        Layout.alignment: Qt.AlignTop
                        required property int index
                        readonly property var modelData: Backend.apps[index] ?? { name: "", ram: 0, swap: 0, limit: 0 }
                        readonly property bool running: modelData.running === true
                        Layout.fillWidth: true
                        spacing: 6
                        GridLayout {
                            Layout.fillWidth: true
                            columns: row.width < 420 && row.modelData.limit > 0 ? 1 : 2
                            columnSpacing: 16
                            rowSpacing: 6
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Txt { Layout.fillWidth: true; text: row.modelData.name }
                                Txt {
                                    Layout.fillWidth: true
                                    text: row.running ? Theme.size(row.modelData.ram) + " RAM, " + Theme.size(row.modelData.swap) + " takas"
                                        : "Açık değil, sınır açılınca uygulanır"
                                    size: Theme.small
                                    color: Theme.muted
                                }
                            }
                            RowLayout {
                                spacing: 16
                                Stepper {
                                    visible: row.modelData.limit > 0
                                    label: row.modelData.name + " RAM sınırı"
                                    value: row.modelData.limit
                                    from: 512
                                    to: root.maxLimit
                                    step: 512
                                    format: v => Theme.gigabytes(v)
                                    onPicked: v => Backend.setMemoryLimit(row.modelData.name, v)
                                }
                                TextButton {
                                    objectName: "limit-" + row.modelData.name
                                    visible: row.modelData.limit > 0 || row.modelData.ram + row.modelData.swap >= 200
                                    text: row.modelData.limit > 0 ? "Kaldır" : "Sınırla"
                                    Accessible.name: row.modelData.name + ", RAM sınırını " + (row.modelData.limit > 0 ? "kaldır" : "koy")
                                    // Starts at today's use, so nothing slows down before a lower value is chosen.
                                    onClicked: Backend.setMemoryLimit(row.modelData.name,
                                        row.modelData.limit > 0 ? 0 : Math.min(root.maxLimit, Math.max(1, Math.ceil(row.modelData.ram / 512)) * 512))
                                }
                            }
                        }
                        Item {
                            id: bar
                            visible: row.running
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
        }
    }
    Notice {
        visible: Backend.apps.some(a => a.limit > 0)
        text: "Sınırı aşan uygulama kapanmaz, fazlası sıkıştırılır. Sınır kullandığından çok düşükse uygulama yavaşlar. Bu pencere kapalıyken de geçerlidir."
    }
}
