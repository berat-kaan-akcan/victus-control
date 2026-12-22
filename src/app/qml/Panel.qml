import QtQuick
import QtQuick.Layouts
import VictusKontrol

Rectangle {
    id: root
    default property alias content: column.data
    property alias spacing: column.spacing
    property int padding: 20

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 2 * padding
    implicitWidth: column.implicitWidth + 2 * padding
    color: Theme.panel
    radius: 14

    ColumnLayout {
        id: column
        anchors { fill: parent; margins: root.padding }
        spacing: 14
    }
}
