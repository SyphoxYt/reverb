import QtQuick
import QtQuick.Layouts
import Reverb.Life

GlassSurface {
    id: badgeCard

    property string badgeId: ""
    property string name: ""
    property string category: ""
    property string rarity: "Common"
    property string artType: "prism_focus"
    property bool unlocked: false
    property real progress: 0.0
    property string progressText: ""
    property bool showcased: false

    implicitHeight: 196
    radius: LiquidTheme.radiusCard
    elevation: unlocked ? 2 : 0
    interactive: true
    accentGlow: unlocked
        ? Qt.rgba(LiquidTheme.rarityPrimary(rarity).r, LiquidTheme.rarityPrimary(rarity).g, LiquidTheme.rarityPrimary(rarity).b, hovered ? 0.20 : 0.09)
        : Qt.rgba(0, 0, 0, 0)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 14
        spacing: 8

        RowLayout {
            Layout.fillWidth: true

            // Rarity pill tag
            Rectangle {
                radius: LiquidTheme.radiusPill
                color: badgeCard.unlocked
                    ? Qt.rgba(LiquidTheme.rarityPrimary(rarity).r, LiquidTheme.rarityPrimary(rarity).g, LiquidTheme.rarityPrimary(rarity).b, 0.16)
                    : Qt.rgba(1, 1, 1, 0.06)
                border.width: 1
                border.color: badgeCard.unlocked
                    ? Qt.rgba(LiquidTheme.rarityPrimary(rarity).r, LiquidTheme.rarityPrimary(rarity).g, LiquidTheme.rarityPrimary(rarity).b, 0.45)
                    : Qt.rgba(1, 1, 1, 0.10)
                implicitWidth: rarText.implicitWidth + 14
                implicitHeight: 20

                Text {
                    id: rarText
                    anchors.centerIn: parent
                    text: badgeCard.rarity
                    color: badgeCard.unlocked ? LiquidTheme.rarityPrimary(rarity) : LiquidTheme.textMuted
                    font.family: LiquidTheme.bodyFont
                    font.pixelSize: 10
                    font.weight: Font.DemiBold
                }
            }

            Item { Layout.fillWidth: true }

            // Showcase star pill indicator
            Rectangle {
                visible: badgeCard.showcased
                radius: LiquidTheme.radiusPill
                color: Qt.rgba(0.97, 0.76, 0.28, 0.18)
                border.width: 1
                border.color: Qt.rgba(0.97, 0.76, 0.28, 0.5)
                implicitWidth: pinTxt.implicitWidth + 10
                implicitHeight: 20

                Text {
                    id: pinTxt
                    anchors.centerIn: parent
                    text: "PINNED"
                    color: LiquidTheme.accentAmber
                    font.family: LiquidTheme.bodyFont
                    font.pixelSize: 9
                    font.weight: Font.Bold
                }
            }
        }

        // Emblem centerpiece
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            BadgeArtwork {
                anchors.centerIn: parent
                size: 74
                artType: badgeCard.artType
                rarity: badgeCard.rarity
                unlocked: badgeCard.unlocked
                scale: badgeCard.hovered && !Motion.reduced ? 1.07 : 1.0
                Behavior on scale { NumberAnimation { duration: Motion.fast; easing.type: Motion.easeSpring } }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Text {
                Layout.fillWidth: true
                text: badgeCard.name
                horizontalAlignment: Text.AlignHCenter
                color: badgeCard.unlocked ? LiquidTheme.textPrimary : LiquidTheme.textSecondary
                font.family: LiquidTheme.displayFont
                font.pixelSize: 13
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            // Progress bar
            Rectangle {
                Layout.fillWidth: true
                height: 4
                radius: 2
                color: Qt.rgba(1, 1, 1, 0.08)

                Rectangle {
                    height: parent.height
                    width: parent.width * Math.max(0.0, Math.min(1.0, badgeCard.progress))
                    radius: 2
                    color: badgeCard.unlocked ? LiquidTheme.rarityPrimary(rarity) : LiquidTheme.accentBlue
                    Behavior on width { NumberAnimation { duration: Motion.standard; easing.type: Motion.easeOut } }
                }
            }

            Text {
                Layout.fillWidth: true
                text: badgeCard.unlocked ? "Unlocked" : badgeCard.progressText
                horizontalAlignment: Text.AlignHCenter
                color: badgeCard.unlocked ? LiquidTheme.accentEmerald : LiquidTheme.textMuted
                font.family: LiquidTheme.bodyFont
                font.pixelSize: 10
                font.weight: badgeCard.unlocked ? Font.DemiBold : Font.Normal
            }
        }
    }
}
