import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Layouts
import VictusKontrol

C.ScrollView {
    id: root
    property string title
    default property alias content: column.data
    readonly property bool narrow: width < 640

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
            Layout.fillWidth: true
            text: root.title
            size: Theme.title
            font.weight: Font.DemiBold
            Accessible.role: Accessible.Heading
        }
        Notice { problem: true; text: Backend.error || Backend.saveError }
    }
}
