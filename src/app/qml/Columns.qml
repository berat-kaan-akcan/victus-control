import QtQuick
import QtQuick.Layouts

// Two equal columns side by side, or one below the other in a narrow window.
GridLayout {
    property bool wide: true
    Layout.fillWidth: true
    columns: wide ? 2 : 1
    columnSpacing: 20
    rowSpacing: 20
    uniformCellWidths: true
}
