import QtQuick
import Reverb.Life

Item {
    id: btn

    property string text: ""
    property string iconName: ""
    property bool primary: false
    property bool active: false
    property bool compact: false
    property color accent: LiquidTheme.accentCyan

    signal clicked()

    implicitHeight: compact ? 32 : 36
    implicitWidth: row.implicitWidth + (compact ? 22 : 28)

    scale: Motion.scaleForPress(ma.pressed, ma.containsMouse)
    Behavior on scale {
        NumberAnimation { duration: Motion.micro; easing.type: Motion.easeOut }
    }

    Rectangle {
        anchors.fill: parent
        radius: LiquidTheme.radiusPill
        color: {
            if (btn.primary) {
                return ma.pressed ? Qt.rgba(0.28, 0.72, 0.90, 0.36)
                     : ma.containsMouse ? Qt.rgba(0.35, 0.89, 0.93, 0.30)
                     : Qt.rgba(0.31, 0.62, 0.98, 0.22)
            }
            if (btn.active) {
                return ma.containsMouse ? Qt.rgba(1, 1, 1, 0.20) : Qt.rgba(1, 1, 1, 0.14)
            }
            return ma.pressed ? Qt.rgba(1, 1, 1, 0.15)
                 : ma.containsMouse ? Qt.rgba(1, 1, 1, 0.11)
                 : Qt.rgba(1, 1, 1, 0.06)
        }
        border.width: 1
        border.color: {
            if (btn.primary) return Qt.rgba(accent.r, accent.g, accent.b, ma.containsMouse ? 0.68 : 0.45)
            if (btn.active) return Qt.rgba(1, 1, 1, 0.34)
            return Qt.rgba(1, 1, 1, ma.containsMouse ? 0.24 : 0.12)
        }
        Behavior on color { ColorAnimation { duration: Motion.micro } }
        Behavior on border.color { ColorAnimation { duration: Motion.micro } }

        // Specular top curve gleam
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.leftMargin: 6
            anchors.rightMargin: 6
            height: parent.height * 0.48
            radius: LiquidTheme.radiusPill
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0.18) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }
    }

    Row {
        id: row
        anchors.centerIn: parent
        spacing: 7

        LiquidIcon {
            visible: btn.iconName.length > 0
            name: btn.iconName
            size: btn.compact ? 14 : 15
            color: btn.primary ? LiquidTheme.accentCyan : (btn.active ? LiquidTheme.textPrimary : LiquidTheme.textSecondary)
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            visible: btn.text.length > 0
            text: btn.text
            color: (btn.primary || btn.active || ma.containsMouse) ? LiquidTheme.textPrimary : LiquidTheme.textSecondary
            font.family: LiquidTheme.bodyFont
            font.pixelSize: btn.compact ? 12 : 13
            font.weight: (btn.primary || btn.active) ? Font.DemiBold : Font.Medium
            anchors.verticalCenter: parent.verticalCenter
            Behavior on color { ColorAnimation { duration: Motion.micro } }
        }
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: btn.clicked()
    }
}
