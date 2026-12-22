import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import QtQuick.Window
import VictusKontrol

Window {
    id: root
    property string currentPage: "OverviewPage"
    readonly property bool compact: width < 820

    title: "Victus Kontrol"
    width: 1120
    height: 760
    minimumWidth: 480
    minimumHeight: 670
    visible: true
    color: Theme.ink

    function openPage(name) { currentPage = name; }

    // No measuring while nobody is looking.
    Binding {
        target: Backend
        property: "active"
        value: root.visible && root.visibility !== Window.Minimized
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillHeight: true
            implicitWidth: root.compact ? 64 : 200
            color: Theme.panel

            ColumnLayout {
                anchors { left: parent.left; right: parent.right; top: parent.top; margins: 10; topMargin: 24 }
                spacing: 4
                Repeater {
                    model: [
                        { page: "OverviewPage", text: "Genel", icon: "gauge" },
                        { page: "ProfilesPage", text: "Profiller", icon: "profiles" },
                        { page: "FansPage", text: "Fanlar", icon: "fan" },
                        { page: "GamesPage", text: "Oyun modu", icon: "game" },
                        { page: "KeyboardPage", text: "Klavye", icon: "keyboard" },
                        { page: "BatteryPage", text: "Pil", icon: "battery" },
                        { page: "MemoryPage", text: "Bellek", icon: "memory" },
                        { page: "DiskPage", text: "SSD", icon: "disk" },
                        { page: "PowerPage", text: "Güç", icon: "performance" },
                        { page: "GraphicsPage", text: "Ekran kartı", icon: "gpu" },
                        { page: "DriversPage", text: "Sürücüler", icon: "drivers" },
                        { page: "WarningsPage", text: "Uyarılar", icon: "bell" },
                        { page: "SettingsPage", text: "Ayarlar", icon: "settings" }
                    ]
                    T.AbstractButton {
                        id: item
                        required property var modelData
                        readonly property bool selected: root.currentPage === modelData.page
                        Layout.fillWidth: true
                        implicitHeight: 44
                        hoverEnabled: true
                        text: modelData.text
                        Accessible.name: text
                        onClicked: root.openPage(modelData.page)
                        background: Rectangle {
                            radius: 10
                            color: item.selected ? Theme.raised : item.hovered ? Qt.alpha(Theme.raised, 0.5) : "transparent"
                            border.width: item.visualFocus ? 2 : 0
                            border.color: Theme.text
                        }
                        contentItem: Item {
                            Icon {
                                id: icon
                                x: 11
                                anchors.verticalCenter: parent.verticalCenter
                                name: item.modelData.icon
                                color: item.selected ? Theme.accent : Theme.muted
                            }
                            Txt {
                                visible: !root.compact
                                anchors { left: icon.right; leftMargin: 12; right: parent.right; verticalCenter: parent.verticalCenter }
                                text: item.text
                                color: item.selected ? Theme.text : Theme.muted
                                font.weight: item.selected ? Font.DemiBold : Font.Normal
                            }
                        }
                        Tip { visible: root.compact && item.hovered; x: item.width + 6; y: 6; text: item.text }
                    }
                }
            }
        }
        Loader {
            Layout.fillWidth: true
            Layout.fillHeight: true
            objectName: "page"
            source: root.currentPage + ".qml"
        }
    }
}
