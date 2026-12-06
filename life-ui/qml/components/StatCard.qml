import QtQuick
import QtQuick.Layouts
import Reverb.Life

GlassSurface {
    id: card

    property string label: ""
    property real value: 0
    property int decimals: 0
    property string suffix: ""
    property string valueText: "" // if set, uses string instead of numeric counter
    property string subtitle: ""
    property string iconName: "spark"
    property color accent: LiquidTheme.accentCyan
    property bool compactFormat: false

    implicitHeight: 114
    radius: LiquidTheme.radiusCard
    elevation: 1
    interactive: true
    accentGlow: hovered ? Qt.rgba(accent.r, accent.g, accent.b, 0.14) : Qt.rgba(accent.r, accent.g, accent.b, 0.04)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 16
        spacing: 6

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                Layout.fillWidth: true
                text: card.label.toUpperCase()
                color: LiquidTheme.textSecondary
                font.family: LiquidTheme.bodyFont
                font.pixelSize: 11
                font.weight: Font.DemiBold
                font.letterSpacing: 0.7
                elide: Text.ElideRight
            }

            Rectangle {
                width: 26
                height: 26
                radius: 8
                color: Qt.rgba(card.accent.r, card.accent.g, card.accent.b, 0.15)
                border.width: 1
                border.color: Qt.rgba(card.accent.r, card.accent.g, card.accent.b, 0.32)

                LiquidIcon {
                    anchors.centerIn: parent
                    name: card.iconName
                    size: 13
                    color: card.accent
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            AnimatedCounter {
                visible: card.valueText.length === 0
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                targetValue: card.value
                decimals: card.decimals
                suffix: card.suffix
                compactFormat: card.compactFormat
                font.pixelSize: 24
                font.weight: Font.Bold
                elide: Text.ElideRight
            }

            Text {
                visible: card.valueText.length > 0
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                text: card.valueText
                color: LiquidTheme.textPrimary
                font.family: LiquidTheme.displayFont
                font.pixelSize: 22
                font.weight: Font.Bold
                elide: Text.ElideRight
            }
        }

        Text {
            visible: card.subtitle.length > 0
            Layout.fillWidth: true
            text: card.subtitle
            color: LiquidTheme.textMuted
            font.family: LiquidTheme.bodyFont
            font.pixelSize: 11
            elide: Text.ElideRight
        }
    }
}
