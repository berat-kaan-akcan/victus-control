import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Layouts
import VictusKontrol

C.ScrollView {
    id: root
    property string title
    default property alias content: column.data
    readonly property bool narrow: width < 640
    readonly property bool wide: width > 780 // room for two columns
    // What is left below the title and the notices before the page would have to scroll.
    readonly property real space: height - 56 - heading.height - column.spacing
        - Array.from(column.children).reduce((sum, c) => c.isNotice && c.visible ? sum + c.height + column.spacing : sum, 0)

    contentWidth: availableWidth
    contentHeight: column.implicitHeight + 56
    C.ScrollBar.horizontal.policy: C.ScrollBar.AlwaysOff

    ColumnLayout {
        id: column
        x: root.narrow ? 16 : 32
        y: 28
        width: Math.min(root.availableWidth - 2 * x, 1040)
        spacing: 20

        Txt {
            id: heading
            Layout.fillWidth: true
            text: root.title
            size: Theme.title
            font.weight: Font.DemiBold
            Accessible.role: Accessible.Heading
        }
        Notice { problem: true; text: Backend.error || Backend.saveError }
    }
}
