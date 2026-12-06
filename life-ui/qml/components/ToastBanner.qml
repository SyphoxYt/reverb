import QtQuick
import QtQuick.Layouts
import Reverb.Life

GlassSurface {
    id: toast

    property string titleText: ""
    property string bodyText: ""
    property bool showing: false

    radius: 16
    elevation: 3
    implicitWidth: Math.min(360, row.implicitWidth + 32)
    implicitHeight: 56
    accentGlow: Qt.rgba(0.35, 0.89, 0.93, 0.18)

    visible: opacity > 0.01
    opacity: showing ? 1.0 : 0.0
    transform: Translate {
        y: toast.showing ? 0 : -14
        Behavior on y { NumberAnimation { duration: Motion.fast; easing.type: Motion.easeOut } }
    }

    Behavior on opacity { NumberAnimation { duration: Motion.fast; easing.type: Motion.easeOut } }

    function show(title, body) {
        titleText = title
        bodyText = body
        showing = true
        hideTimer.restart()
    }

    Timer {
        id: hideTimer
        interval: 2800
        onTriggered: toast.showing = false
    }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        spacing: 10

        Rectangle {
            width: 28
            height: 28
            radius: 14
            color: Qt.rgba(0.35, 0.89, 0.93, 0.18)
            border.width: 1
            border.color: LiquidTheme.accentCyan

            LiquidIcon {
                anchors.centerIn: parent
                name: "check"
                size: 13
                color: LiquidTheme.accentCyan
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 1

            Text {
                text: toast.titleText
                color: LiquidTheme.textPrimary
                font.family: LiquidTheme.displayFont
                font.pixelSize: 12
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                text: toast.bodyText
                color: LiquidTheme.textSecondary
                font.family: LiquidTheme.bodyFont
                font.pixelSize: 11
                elide: Text.ElideRight
            }
        }
    }
}
