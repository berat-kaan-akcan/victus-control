import QtQuick
import QtQuick.Layouts
import VictusKontrol

PageFrame {
    id: root
    readonly property var s: Backend.settings
    readonly property string mode: s.fanMode
    property int curveFan: 1
    readonly property bool beside: wide && mode === "curve" // dials to the left of the curve
    readonly property real curveSpace: space - 176
    readonly property int dialSize: beside ? Math.max(130, Math.min(170, (curveSpace - 68) / 1.74))
        : Math.min(mode === "curve" ? 170 : 280, (width - 64) / 2, wide ? Math.max(170, (space - 346) / 0.87) : 280)

    title: "Fanlar"

    Notice {
        text: {
            if (!Backend.serviceRunning)
                return "Fan servisi çalışmıyor. Seçimlerin kaydedilir ama fanlara uygulanmaz.";
            if (Backend.service.reason === "overheat")
                return "Sıcaklık sınırı aşıldı. Fanlar soğuyana kadar tam hızda.";
            if (Backend.service.reason === "no-sensor")
                return "Sıcaklık okunamıyor. Güvenlik için fanlar otomatikte.";
            if (Backend.service.reason === "handover")
                return "Bilgisayar soğuyana kadar fanları uygulama yönetiyor, sonra kontrol bilgisayara geçecek.";
            return "";
        }
        problem: Backend.serviceRunning && Backend.service.reason !== "handover"
    }

    Notice {
        text: {
            const fans = { "fixed": "sabit devirde", "curve": "eğriyle çalışıyor", "max": "tam hızda" }[Backend.service.gameFans];
            return fans ? "Oyun modu açık, fanlar şimdi " + fans + ". Aşağıdan bir mod seçersen o geçerli olur." : "";
        }
    }

    Segmented {
        objectName: "fanModes"
        Layout.fillWidth: true
        strong: true
        itemHeight: 44
        current: root.mode
        options: [
            { value: "auto", text: "Otomatik" },
            { value: "fixed", text: "Sabit devir" },
            { value: "curve", text: "Eğri" },
            { value: "max", text: "Tam hız" }
        ]
        onPicked: value => Backend.set("fanMode", value)
    }
    Txt {
        Layout.fillWidth: true
        color: Theme.muted
        wrapMode: Text.WordWrap
        text: ({
            "auto": "Fan hızına bilgisayar karar verir.",
            "fixed": "Fanlar seçtiğin devirde döner. Göstergedeki beyaz noktayı sürükle.",
            "curve": "Fan hızı sıcaklığa göre değişir. Noktaları yukarı veya aşağı sürükle.",
            "max": "İki fan da en yüksek devirde döner."
        })[root.mode]
    }

    component FanColumn: ColumnLayout {
        id: fan
        required property int number
        property string label
        spacing: 6
        Layout.alignment: Qt.AlignTop
        FanDial {
            objectName: "dial" + fan.number
            Layout.preferredWidth: root.dialSize
            Layout.preferredHeight: root.dialSize * 0.87 + 24
            Layout.alignment: Qt.AlignHCenter
            label: fan.label
            rpm: Backend.now["fan" + fan.number]
            editable: root.mode === "fixed"
            target: root.s["fixedRpm" + fan.number]
            onPicked: rpm => Backend.setFixedRpm(fan.number, rpm)
        }
        Stepper {
            visible: root.mode === "fixed"
            Layout.alignment: Qt.AlignHCenter
            label: fan.label + " devri"
            value: root.s["fixedRpm" + fan.number]
            from: 2000
            to: 5800
            step: 100
            onPicked: value => Backend.setFixedRpm(fan.number, value)
        }
    }
    GridLayout {
        Layout.fillWidth: root.mode === "curve"
        Layout.alignment: Qt.AlignHCenter
        columns: root.beside ? 2 : 1
        columnSpacing: 28
        rowSpacing: 20
        GridLayout {
            Layout.alignment: Qt.AlignHCenter
            columns: root.beside ? 1 : 2
            columnSpacing: root.narrow ? 8 : 56
            rowSpacing: 20
            FanColumn { number: 1; label: "İşlemci fanı" }
            FanColumn { number: 2; label: "Ekran kartı fanı" }
        }
        Panel {
            visible: root.mode === "curve"
            Flow {
                Layout.fillWidth: true
                spacing: 12
                Segmented {
                    current: root.curveFan
                    options: [{ value: 1, text: "İşlemci fanı" }, { value: 2, text: "Ekran kartı fanı" }]
                    onPicked: value => root.curveFan = value
                }
                Segmented {
                    current: root.s.fanUnit
                    options: [{ value: "rpm", text: "Devir" }, { value: "percent", text: "Yüzde" }]
                    onPicked: value => Backend.set("fanUnit", value)
                }
            }
            CurveEditor {
                Layout.fillWidth: true
                fan: root.curveFan
                inRpm: root.s.fanUnit === "rpm"
                currentTemp: Backend.now.cpuTemp
                Layout.preferredHeight: root.wide ? Math.max(200, Math.min(340, root.curveSpace - 92)) : 300
            }
        }
    }

    Panel {
        visible: root.mode === "fixed"
        SettingRow {
            title: "İki fanı birlikte ayarla"
            detail: "Birini değiştirince diğeri de aynı devre geçer"
            Toggle {
                checked: root.s.linkFans
                Accessible.name: "İki fanı birlikte ayarla"
                onClicked: Backend.set("linkFans", checked)
            }
        }
    }

    Txt {
        visible: root.mode === "fixed" || root.mode === "curve"
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.muted
        size: Theme.small
        text: "Donanımı korumak için 70 °C ve üstünde hız 2400 devrin altına inmez. İşlemci "
            + root.s.cpuMaxTemp + " °C'ye veya ekran kartı " + root.s.gpuMaxTemp + " °C'ye ulaşırsa fanlar tam hıza çıkar."
    }
}
