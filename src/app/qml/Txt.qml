import QtQuick
import VictusKontrol

Text {
    property int size: Theme.body
    color: Theme.text
    font.family: Application.font.family
    font.pixelSize: size
    font.features: { "tnum": 1 }
    elide: wrapMode === Text.NoWrap ? Text.ElideRight : Text.ElideNone
    textFormat: Text.PlainText
}
