import QtQuick
import QtQuick.Layouts
import Reverb.Life

Item {
    id: modal
    anchors.fill: parent
    visible: _openProgress > 0.01

    property bool isOpen: false
    property var badgeData: null
    property real _openProgress: 0.0

    function openWith(data) {
        badgeData = data
        isOpen = true
    }

    function close() {
        isOpen = false
    }

    NumberAnimation {
        target: modal
        property: "_openProgress"
        to: modal.isOpen ? 1.0 : 0.0
        duration: Motion.fast
        easing.type: Motion.easeQuint
        running: true
    }

    onIsOpenChanged: {
        anim.stop()
        anim.to = isOpen ? 1.0 : 0.0
        anim.start()
    }

    NumberAnimation {
        id: anim
        target: modal
        property: "_openProgress"
        duration: Motion.fast
        easing.type: Motion.easeQuint
    }

    // Dim backdrop
    Rectangle {
        anchors.fill: parent
        color: LiquidTheme.modalOverlayTint
        opacity: modal._openProgress

        MouseArea {
            anchors.fill: parent
            onClicked: modal.close()
        }
    }

    GlassSurface {
        width: Math.min(460, parent.width - 64)
        height: contentCol.implicitHeight + 48
        anchors.centerIn: parent
        radius: 24
        elevation: 3
        opacity: modal._openProgress
        scale: 0.92 + 0.08 * modal._openProgress
        accentGlow: badgeData && badgeData.unlocked
            ? Qt.rgba(LiquidTheme.rarityPrimary(badgeData.rarity).r, LiquidTheme.rarityPrimary(badgeData.rarity).g, LiquidTheme.rarityPrimary(badgeData.rarity).b, 0.16)
            : Qt.rgba(0, 0, 0, 0)

        // Absorb clicks inside modal card
        MouseArea { anchors.fill: parent }

        ColumnLayout {
            id: contentCol
            anchors.fill: parent
            anchors.margins: 24
            spacing: 16

            RowLayout {
                Layout.fillWidth: true

                Rectangle {
                    radius: LiquidTheme.radiusPill
                    color: badgeData
                        ? Qt.rgba(LiquidTheme.rarityPrimary(badgeData.rarity).r, LiquidTheme.rarityPrimary(badgeData.rarity).g, LiquidTheme.rarityPrimary(badgeData.rarity).b, 0.18)
                        : Qt.rgba(1, 1, 1, 0.1)
                    border.width: 1
                    border.color: badgeData ? LiquidTheme.rarityPrimary(badgeData.rarity) : LiquidTheme.borderSoft
                    implicitWidth: catLbl.implicitWidth + 16
                    implicitHeight: 24

                    Text {
                        id: catLbl
                        anchors.centerIn: parent
                        text: badgeData ? (badgeData.rarity.toUpperCase() + "  ·  " + badgeData.category.toUpperCase()) : ""
                        color: badgeData ? LiquidTheme.rarityPrimary(badgeData.rarity) : LiquidTheme.textSecondary
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 10
                        font.weight: Font.Bold
                        font.letterSpacing: 0.7
                    }
                }

                Item { Layout.fillWidth: true }

                LiquidButton {
                    compact: true
                    iconName: "close"
                    onClicked: modal.close()
                }
            }

            Item {
                Layout.fillWidth: true
                height: 112

                BadgeArtwork {
                    anchors.centerIn: parent
                    size: 106
                    artType: badgeData ? badgeData.artType : "prism_focus"
                    rarity: badgeData ? badgeData.rarity : "Common"
                    unlocked: badgeData ? badgeData.unlocked : false
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 6

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: badgeData ? badgeData.name : ""
                    color: LiquidTheme.textPrimary
                    font.family: LiquidTheme.displayFont
                    font.pixelSize: 22
                    font.weight: Font.Bold
                }

                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: badgeData ? badgeData.description : ""
                    color: LiquidTheme.textSecondary
                    font.family: LiquidTheme.bodyFont
                    font.pixelSize: 13
                }
            }

            GlassSurface {
                Layout.fillWidth: true
                height: 76
                radius: 14
                elevation: 0

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: badgeData ? badgeData.conditionText : ""
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: badgeData ? badgeData.progressText : ""
                            color: LiquidTheme.accentCyan
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }
                    }

                    Rectangle {
                        Layout.fillWidth: true
                        height: 6
                        radius: 3
                        color: Qt.rgba(1, 1, 1, 0.10)

                        Rectangle {
                            height: parent.height
                            width: parent.width * (badgeData ? Math.max(0.0, Math.min(1.0, badgeData.progress)) : 0)
                            radius: 3
                            color: badgeData && badgeData.unlocked ? LiquidTheme.accentEmerald : LiquidTheme.accentCyan
                        }
                    }

                    Text {
                        text: badgeData && badgeData.unlocked
                            ? ("Unlocked on " + LifeBackend.formatDate(badgeData.unlockedAt))
                            : "In progress — keep playing to unlock"
                        color: LiquidTheme.textMuted
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 11
                    }
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: 10

                LiquidButton {
                    Layout.fillWidth: true
                    primary: badgeData && badgeData.unlocked
                    text: badgeData && badgeData.showcased ? "Remove from Overview Showcase" : "Pin to Overview Showcase"
                    onClicked: {
                        if (badgeData) {
                            LifeBackend.toggleShowcaseBadge(badgeData.badgeId)
                            var copy = Object.assign({}, badgeData)
                            copy.showcased = !copy.showcased
                            badgeData = copy
                        }
                    }
                }

                LiquidButton {
                    text: "Done"
                    onClicked: modal.close()
                }
            }
        }
    }
}
