import QtQuick
import QtQuick.Layouts
import Reverb.Life

Item {
    id: vaultView

    property string categoryFilter: "All"
    property string rarityFilter: "All"
    property int statusFilter: 0 // 0=All, 1=Unlocked, 2=Locked
    property var raritySummary: []

    signal badgeSelected(var badgeData)

    function refreshSummary() {
        raritySummary = LifeBackend.getRaritySummary()
    }

    Component.onCompleted: refreshSummary()
    Connections {
        target: LifeBackend
        function onDataUpdated() { vaultView.refreshSummary() }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 12

        // Vault Collection Overview Hero + Rarity Tiers
        GlassSurface {
            Layout.fillWidth: true
            implicitHeight: heroCol.implicitHeight + 30
            radius: LiquidTheme.radiusHero
            elevation: 2
            accentGlow: Qt.rgba(LiquidTheme.accentViolet.r, LiquidTheme.accentViolet.g, LiquidTheme.accentViolet.b, 0.14)

            ColumnLayout {
                id: heroCol
                anchors.fill: parent
                anchors.margins: 16
                spacing: 10

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            text: "REVERB VAULT"
                            color: LiquidTheme.accentCyan
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 10
                            font.weight: Font.Bold
                            font.letterSpacing: 1.2
                        }
                        Text {
                            text: "Collectibles, Achievements & Showcase"
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 17
                            font.weight: Font.Bold
                        }
                    }

                    GlassSurface {
                        radius: LiquidTheme.radiusPill
                        elevation: 0
                        implicitWidth: pctLbl.implicitWidth + 24
                        implicitHeight: 30
                        Text {
                            id: pctLbl
                            anchors.centerIn: parent
                            text: LifeBackend.unlockedBadgesCount + " / " + LifeBackend.totalBadgesCount + "  (" + Math.round(LifeBackend.badgeCompletionPct) + "%)"
                            color: LiquidTheme.accentCyan
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 12
                            font.weight: Font.Bold
                        }
                    }
                }

                // Collection Progress Track
                Rectangle {
                    Layout.fillWidth: true
                    height: 6
                    radius: 3
                    color: Qt.rgba(1, 1, 1, 0.08)

                    Rectangle {
                        height: parent.height
                        width: parent.width * Math.max(0.0, Math.min(1.0, LifeBackend.badgeCompletionPct / 100.0))
                        radius: 3
                        gradient: Gradient {
                            orientation: Gradient.Horizontal
                            GradientStop { position: 0.0; color: LiquidTheme.accentCyan }
                            GradientStop { position: 1.0; color: LiquidTheme.accentViolet }
                        }
                        Behavior on width { NumberAnimation { duration: Motion.standard; easing.type: Motion.easeOut } }
                    }
                }

                // 7 Rarity Breakdown Clickable Chips
                Flow {
                    Layout.fillWidth: true
                    spacing: 6

                    Repeater {
                        model: vaultView.raritySummary

                        GlassSurface {
                            readonly property string rar: modelData.rarity
                            readonly property bool isSel: vaultView.rarityFilter === rar
                            readonly property color rCol: LiquidTheme.rarityPrimary(rar)
                            radius: LiquidTheme.radiusPill
                            elevation: isSel ? 2 : 0
                            interactive: true
                            implicitWidth: chipRow.implicitWidth + 18
                            implicitHeight: 26
                            accentGlow: isSel ? Qt.rgba(rCol.r, rCol.g, rCol.b, 0.24) : Qt.rgba(0, 0, 0, 0)
                            onClicked: vaultView.rarityFilter = (isSel ? "All" : rar)

                            Row {
                                id: chipRow
                                anchors.centerIn: parent
                                spacing: 5
                                Rectangle {
                                    width: 7
                                    height: 7
                                    radius: 3.5
                                    color: rCol
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                Text {
                                    text: rar + " " + modelData.unlocked + "/" + modelData.total
                                    color: isSel ? LiquidTheme.textPrimary : LiquidTheme.textSecondary
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 10
                                    font.weight: isSel ? Font.Bold : Font.Medium
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                        }
                    }
                }
            }
        }

        // Featured Showcase Strip
        GlassSurface {
            visible: LifeBackend.showcaseBadges.length > 0
            Layout.fillWidth: true
            implicitHeight: 68
            radius: LiquidTheme.radiusCard
            elevation: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 12

                ColumnLayout {
                    spacing: 1
                    Text {
                        text: "PINNED SHOWCASE"
                        color: LiquidTheme.accentAmber
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 10
                        font.weight: Font.Bold
                        font.letterSpacing: 0.9
                    }
                    Text {
                        text: LifeBackend.showcaseBadges.length + " featured"
                        color: LiquidTheme.textMuted
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 11
                    }
                }

                Item { width: 6 }

                Row {
                    Layout.fillWidth: true
                    spacing: 8
                    Repeater {
                        model: LifeBackend.showcaseBadges.length
                        GlassSurface {
                            readonly property var sb: LifeBackend.showcaseBadges[index]
                            height: 46
                            width: showRow.implicitWidth + 20
                            radius: LiquidTheme.radiusControl
                            elevation: 0
                            Row {
                                id: showRow
                                anchors.centerIn: parent
                                spacing: 8
                                BadgeArtwork {
                                    size: 32
                                    artType: sb.artType || "prism_focus"
                                    rarity: sb.rarity || "Common"
                                    unlocked: sb.unlocked !== false
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                Text {
                                    text: sb.name || ""
                                    color: LiquidTheme.textPrimary
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 11
                                    font.weight: Font.DemiBold
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                        }
                    }
                }
            }
        }

        // Category + Rarity + Status Filter Bar
        GlassSurface {
            Layout.fillWidth: true
            implicitHeight: filterFlow.implicitHeight + 16
            radius: LiquidTheme.radiusCard
            elevation: 1

            Flow {
                id: filterFlow
                anchors.fill: parent
                anchors.margins: 8
                spacing: 6

                Repeater {
                    model: ["All", "Time", "Progression", "Dedication", "Deaths", "Levels", "Special"]
                    LiquidButton {
                        compact: true
                        text: modelData
                        active: vaultView.categoryFilter === modelData
                        onClicked: vaultView.categoryFilter = modelData
                    }
                }

                Item { width: 10; height: 1 }

                Repeater {
                    model: [
                        { label: "All States", val: 0 },
                        { label: "Unlocked", val: 1 },
                        { label: "Locked", val: 2 }
                    ]
                    LiquidButton {
                        compact: true
                        text: modelData.label
                        active: vaultView.statusFilter === modelData.val
                        onClicked: vaultView.statusFilter = modelData.val
                    }
                }

                LiquidButton {
                    visible: vaultView.rarityFilter !== "All"
                    compact: true
                    primary: true
                    text: "Rarity: " + vaultView.rarityFilter + " ×"
                    onClicked: vaultView.rarityFilter = "All"
                }
            }
        }

        // Vault Collectible Grid
        Flickable {
            id: gridFlick
            Layout.fillWidth: true
            Layout.fillHeight: true
            contentWidth: width
            contentHeight: vaultFlow.implicitHeight + 20
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            readonly property int cols: Math.max(2, Math.floor((width + 12) / 206))
            readonly property real cardW: Math.floor((width - (cols - 1) * 12) / cols)

            Flow {
                id: vaultFlow
                width: gridFlick.width
                spacing: 12

                Repeater {
                    model: LifeBackend.badgesModel

                    BadgeCard {
                        readonly property bool matchesCat: vaultView.categoryFilter === "All" || model.category === vaultView.categoryFilter
                        readonly property bool matchesRarity: vaultView.rarityFilter === "All" || model.rarity === vaultView.rarityFilter
                        readonly property bool matchesStatus: vaultView.statusFilter === 0
                            || (vaultView.statusFilter === 1 && model.unlocked)
                            || (vaultView.statusFilter === 2 && !model.unlocked)

                        visible: matchesCat && matchesRarity && matchesStatus
                        width: gridFlick.cardW
                        height: 196
                        badgeId: model.badgeId
                        name: model.name
                        category: model.category
                        rarity: model.rarity
                        artType: model.artType
                        unlocked: model.unlocked
                        progress: model.progress
                        progressText: model.progressText
                        showcased: model.showcased
                        enterIndex: Math.min(index, 12)

                        onClicked: vaultView.badgeSelected({
                            badgeId: model.badgeId,
                            name: model.name,
                            category: model.category,
                            rarity: model.rarity,
                            description: model.description,
                            conditionText: model.conditionText,
                            artType: model.artType,
                            unlocked: model.unlocked,
                            unlockedAt: model.unlockedAt,
                            progress: model.progress,
                            progressText: model.progressText,
                            showcased: model.showcased
                        })
                    }
                }
            }
        }
    }
}
