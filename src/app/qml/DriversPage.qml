import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var v: Backend.versions
    readonly property var updates: Updater.updates
    readonly property bool choosing: Backend.settings.updateMode === "selected"
    readonly property int chosen: updates.filter(u => !u.aur && !u.skipped).length
    title: "Sürücüler"

    // Coming back from the terminal shows the new state.
    Component.onCompleted: Updater.refresh()
    Connections {
        target: root.Window.window
        function onActiveChanged() { if (root.Window.window.active) Updater.refresh(); }
    }

    function plain(version) { return version ? version.replace(/^\d+:/, "").replace(/-[^-]*$/, "") : ""; }

    component DriverRow: SettingRow {
        id: driver
        property string packageName
        property string version
        readonly property var pending: root.updates.find(u => u.name === driver.packageName)
        property string note
        detail: pending ? "Yeni sürüm: " + root.plain(pending.to) : note
        Txt {
            text: driver.version || "–"
            color: driver.pending ? Theme.accent : Theme.text
        }
    }

    Notice {
        problem: true
        text: Updater.restart === "kernel" ? "Çekirdek güncellendi. Yenisinin çalışması için bilgisayarı yeniden başlat."
            : Updater.restart === "nvidia" ? "NVIDIA sürücüsü güncellendi. Yenisinin çalışması için bilgisayarı yeniden başlat." : ""
    }
    Notice { problem: true; text: Updater.error }

    Columns {
        wide: root.wide
        Stack {
            Panel {
                GridLayout {
                    id: head
                    Layout.fillWidth: true
                    columns: width < state.implicitWidth + buttons.implicitWidth + columnSpacing ? 1 : 2
                    columnSpacing: 16
                    rowSpacing: 12
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Txt {
                            id: state
                            Layout.fillWidth: true
                            size: Theme.title
                            font.weight: Font.DemiBold
                            text: Updater.checking ? "Denetleniyor"
                                : !Updater.checkedAt.getTime() ? "Güncellemeler denetlenmedi"
                                : root.updates.length === 0 ? "Her şey güncel" : root.updates.length + " güncelleme var"
                        }
                        Txt {
                            Layout.fillWidth: true
                            visible: text.length > 0
                            size: Theme.small
                            color: Theme.muted
                            text: Updater.checkedAt.getTime() ? "Son denetim: " + Qt.formatTime(Updater.checkedAt, "HH:mm") : ""
                        }
                    }
                    RowLayout {
                        id: buttons
                        spacing: 12
                        TextButton { objectName: "checkButton"; text: "Denetle"; enabled: !Updater.checking; onClicked: Updater.check() }
                        TextButton {
                            objectName: "installButton"
                            strong: true
                            visible: root.updates.length > 0
                            enabled: !Updater.checking && (!root.choosing || root.chosen > 0)
                            text: root.choosing ? "Seçilenleri güncelle" : "Güncelle"
                            onClicked: Updater.install(root.choosing)
                        }
                    }
                }
                Scroller {
                    maxHeight: root.wide ? Math.max(120, root.space - 60 - head.height - foot.height - (firmware.visible ? firmware.height + 20 : 0)) : 270
                    Repeater {
                        model: root.updates.length
                        RowLayout {
                            id: row
                            required property int index
                            readonly property var update: root.updates[index] ?? { name: "", from: "", to: "" }
                            Layout.fillWidth: true
                            spacing: 14
                            CheckMark {
                                objectName: "pick-" + row.update.name
                                visible: root.choosing
                                enabled: !row.update.aur
                                opacity: enabled ? 1 : 0
                                checked: !row.update.skipped
                                Accessible.name: row.update.name + " güncellensin"
                                onClicked: Updater.setSkipped(row.update.name, !checked)
                            }
                            Txt { Layout.fillWidth: true; text: row.update.name; font.weight: row.update.driver ? Font.DemiBold : Font.Normal }
                            Txt {
                                Layout.maximumWidth: root.width * (root.wide ? 0.22 : 0.45)
                                text: (row.update.aur ? "AUR, " : "") + (root.plain(row.update.from) === root.plain(row.update.to)
                                    ? root.plain(row.update.to) + ", yeniden derlenmiş" : root.plain(row.update.from) + " → " + root.plain(row.update.to))
                                size: Theme.small
                                color: Theme.muted
                            }
                        }
                    }
                }
                Txt {
                    id: foot
                    Layout.fillWidth: true
                    visible: root.updates.length > 0
                    size: Theme.small
                    color: root.choosing && root.updates.some(u => u.skipped) ? Theme.warning : Theme.muted
                    wrapMode: Text.WordWrap
                    text: !root.choosing ? "Güncelleme terminalde açılır, parolanı orada girersin."
                        : root.updates.some(u => u.skipped) ? "Bazı paketleri atlamak Arch tabanlı sistemleri bozabilir. Sorun çıkarsa hepsini güncelle."
                        : "İşaretini kaldırdığın paketler eski sürümünde kalır. AUR paketleri yalnızca tam sistem güncellemesinde yenilenir."
                }
            }
            Panel {
                id: firmware
                visible: Updater.firmware.length > 0
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 16
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Txt { Layout.fillWidth: true; text: "Aygıt yazılımı güncellemeleri"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
                        Txt { Layout.fillWidth: true; text: "Güncellerken bilgisayarı fişte tut"; size: Theme.small; color: Theme.muted }
                    }
                    TextButton { objectName: "firmwareButton"; text: "Güncelle"; onClicked: Updater.installFirmware() }
                }
                Repeater {
                    model: Updater.firmware
                    SettingRow {
                        required property var modelData
                        title: modelData.name
                        Txt { text: modelData.from + " → " + modelData.to; size: Theme.small; color: Theme.muted }
                    }
                }
            }
        }
        Stack {
            Panel {
                Txt { Layout.fillWidth: true; text: root.v.model || "Bu bilgisayar"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
                DriverRow { title: "NVIDIA sürücüsü"; packageName: "nvidia-utils"; version: root.v.nvidia || "" }
                DriverRow { title: "Mesa"; note: "Intel grafik sürücüsü"; packageName: "mesa"; version: root.plain(Updater.installed.mesa) }
                DriverRow { title: "Linux çekirdeği"; packageName: Updater.installed.kernel ?? ""; version: root.v.kernel || "" }
                DriverRow { title: "Donanım yazılımları"; note: "Wi-Fi, Bluetooth, ses ve ekran kartı için"; packageName: "linux-firmware"; version: root.plain(Updater.installed["linux-firmware"]) }
                DriverRow { title: "İşlemci mikrokodu"; packageName: "intel-ucode"; version: root.plain(Updater.installed["intel-ucode"]) }
                SettingRow { title: "BIOS"; detail: (root.v.biosDate || "").replace(/^(\d+)\/(\d+)\/(\d+)$/, "$2.$1.$3"); Txt { text: root.v.bios || "–" } }
            }
            Panel {
                Txt { Layout.fillWidth: true; text: "Victus Kontrol"; font.weight: Font.DemiBold; Accessible.role: Accessible.Heading }
                SettingRow { title: "Servis"; detail: "Fan, pil ve klavye"; Txt { text: Backend.serviceRunning ? "Çalışıyor" : "Durmuş"; color: Backend.serviceRunning ? Theme.text : Theme.warning } }
                SettingRow {
                    readonly property bool loaded: Backend.service.keyboard === true && Backend.service.charge !== "missing"
                    title: "Klavye ve pil sürücüsü"
                    detail: Updater.missingModules.length === 0 ? ""
                        : "Şu çekirdek için derlenmemiş: " + Updater.missingModules.join(", ") + ". Çekirdeğin headers paketini kur."
                    Txt { text: parent.parent.loaded ? "Yüklü" : "Yüklü değil"; color: parent.parent.loaded ? Theme.text : Theme.warning }
                }
            }
        }
    }
}
