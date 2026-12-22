import QtQuick
import QtQuick.Layouts
import VictusKontrol

ColumnLayout {
    id: root
    property string title
    property string value
    property string detail
    property int figureSize: Theme.figure
    Layout.fillWidth: true
    Layout.preferredWidth: 1
    Layout.alignment: Qt.AlignTop
    spacing: 2
    Txt { Layout.fillWidth: true; text: root.title; color: Theme.muted }
    Txt { Layout.fillWidth: true; text: root.value; size: root.figureSize; font.weight: Font.Medium }
    Txt { Layout.fillWidth: true; visible: text.length > 0; text: root.detail; color: Theme.muted; wrapMode: Text.WordWrap }
}
