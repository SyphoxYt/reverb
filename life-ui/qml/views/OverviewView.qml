import QtQuick
import QtQuick.Layouts
import Reverb.Life

Flickable {
    id: view
    contentWidth: width
    contentHeight: col.implicitHeight + 36
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    signal navigateRequested(int sectionIndex)

    // ---- Today + Career Rank data ------------------------------------------
    property var today: LifeBackend.getTodaySummary()
    property date now: new Date()

    Connections {
        target: LifeBackend
        function onDataUpdated() { view.today = LifeBackend.getTodaySummary() }
        function onPanelVisibilityChanged() {
            if (LifeBackend.panelVisible) {
                view.today = LifeBackend.getTodaySummary()
                view.now = new Date()
            }
        }
    }

    // Clock for the greeting. Only ticks while the dashboard is on screen.
    Timer {
        interval: 30000
        repeat: true
        running: LifeBackend.panelVisible && view.visible
        onTriggered: view.now = new Date()
    }

    readonly property string greeting: {
        var h = now.getHours()
        if (h < 5) return "Late night grind"
        if (h < 12) return "Good morning"
        if (h < 18) return "Good afternoon"
        return "Good evening"
    }

    // Career rank: XP from everything you've done, levels get steadily
    // further apart (cumulative 250 * level^1.6).
    readonly property real careerXp: LifeBackend.totalHours * 120
        + LifeBackend.completedLevels * 400
        + LifeBackend.totalAttempts
        + LifeBackend.unlockedBadgesCount * 150
        + LifeBackend.longestStreak * 50
    function xpForLevel(l) { return 250 * Math.pow(l, 1.6) }
    readonly property int careerLevel: Math.floor(Math.pow(Math.max(0, careerXp) / 250, 1 / 1.6))
    readonly property real careerProgress: {
        var lo = xpForLevel(careerLevel)
        var hi = xpForLevel(careerLevel + 1)
        return hi > lo ? Math.max(0, Math.min(1, (careerXp - lo) / (hi - lo))) : 0
    }
    readonly property var careerTier: {
        var l = careerLevel
        if (l >= 110) return { name: "Legend",  color: "#FF5E9A" }
        if (l >= 80)  return { name: "Master",  color: "#B98CFF" }
        if (l >= 55)  return { name: "Elite",   color: "#5EC8FF" }
        if (l >= 35)  return { name: "Veteran", color: "#47DF8C" }
        if (l >= 20)  return { name: "Grinder", color: "#F7C348" }
        if (l >= 10)  return { name: "Climber", color: "#FF9F43" }
        if (l >= 5)   return { name: "Jumper",  color: "#9FB4CC" }
        return { name: "Rookie", color: "#74839B" }
    }

    function shortDuration(sec) {
        if (sec < 60) return Math.round(sec) + "s"
        var m = Math.floor(sec / 60)
        if (m < 60) return m + "m"
        var h = Math.floor(m / 60)
        var r = m % 60
        return r > 0 ? (h + "h " + r + "m") : (h + "h")
    }

    ColumnLayout {
        id: col
        width: view.width - 8
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 16

        // Greeting line
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 2
            spacing: 10
            Text {
                text: view.greeting
                color: LiquidTheme.textPrimary
                font.family: LiquidTheme.displayFont
                font.pixelSize: 20
                font.weight: Font.Bold
            }
            Text {
                text: Qt.formatTime(view.now, "hh:mm") + "  ·  " + Qt.formatDate(view.now, "dddd, MMM d")
                color: LiquidTheme.textMuted
                font.family: LiquidTheme.bodyFont
                font.pixelSize: 12
                Layout.alignment: Qt.AlignBottom
                Layout.bottomMargin: 3
            }
            Item { Layout.fillWidth: true }
        }

        // Today + Career Rank
        RowLayout {
            Layout.fillWidth: true
            spacing: LiquidTheme.gapGrid

            GlassSurface {
                Layout.fillWidth: true
                Layout.preferredWidth: 3
                implicitHeight: 138
                radius: LiquidTheme.radiusCard
                elevation: 1
                enterIndex: 0
                accentGlow: Qt.rgba(LiquidTheme.accentCyan.r, LiquidTheme.accentCyan.g, LiquidTheme.accentCyan.b, 0.10)

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 18

                    ProgressRing {
                        Layout.preferredWidth: 100
                        Layout.preferredHeight: 100
                        value: view.today.dayProgress || 0
                        color: LiquidTheme.accentCyan
                        centerText: view.shortDuration(view.today.playtimeSec || 0)
                        centerSubText: "TODAY"
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 6

                        Text {
                            text: "TODAY'S SESSION"
                            color: LiquidTheme.accentCyan
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                            font.weight: Font.Bold
                            font.letterSpacing: 1.4
                        }
                        Text {
                            Layout.fillWidth: true
                            text: (view.today.averageSec || 0) > 0
                                ? ((view.today.dayProgress || 0) >= 1
                                    ? "Past your usual day of " + view.shortDuration(view.today.averageSec)
                                    : Math.round(100 * (view.today.dayProgress || 0)) + "% of your usual " + view.shortDuration(view.today.averageSec))
                                : "Play a level to start today's tracking"
                            color: LiquidTheme.textSecondary
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 12
                            elide: Text.ElideRight
                        }

                        Row {
                            spacing: 16
                            Repeater {
                                model: [
                                    { k: "Attempts", v: (view.today.attempts || 0).toLocaleString(), c: LiquidTheme.accentViolet },
                                    { k: "Deaths", v: (view.today.deaths || 0).toLocaleString(), c: LiquidTheme.accentCoral },
                                    { k: "Survival", v: Math.round(100 * (view.today.survival || 0)) + "%", c: LiquidTheme.accentEmerald }
                                ]
                                Column {
                                    spacing: 1
                                    Text {
                                        text: modelData.v
                                        color: modelData.c
                                        font.family: LiquidTheme.displayFont
                                        font.pixelSize: 18
                                        font.weight: Font.Bold
                                    }
                                    Text {
                                        text: modelData.k.toUpperCase()
                                        color: LiquidTheme.textMuted
                                        font.family: LiquidTheme.bodyFont
                                        font.pixelSize: 9
                                        font.weight: Font.Bold
                                        font.letterSpacing: 0.8
                                    }
                                }
                            }
                        }

                        Text {
                            readonly property real delta: (view.today.weekSec || 0) - (view.today.lastWeekSec || 0)
                            visible: (view.today.weekSec || 0) > 0 || (view.today.lastWeekSec || 0) > 0
                            text: "This week " + view.shortDuration(view.today.weekSec || 0)
                                + (delta >= 0 ? "  ▲ " : "  ▼ ") + view.shortDuration(Math.abs(delta)) + " vs last week"
                            color: delta >= 0 ? LiquidTheme.accentEmerald : LiquidTheme.accentAmber
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                        }
                    }
                }
            }

            GlassSurface {
                Layout.fillWidth: true
                Layout.preferredWidth: 2
                implicitHeight: 138
                radius: LiquidTheme.radiusCard
                elevation: 1
                enterIndex: 1
                accentGlow: Qt.rgba(Qt.color(view.careerTier.color).r, Qt.color(view.careerTier.color).g, Qt.color(view.careerTier.color).b, 0.12)
                interactive: true
                onClicked: view.navigateRequested(5)

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 16

                    ProgressRing {
                        Layout.preferredWidth: 100
                        Layout.preferredHeight: 100
                        value: view.careerProgress
                        color: view.careerTier.color
                        centerText: "Lv " + view.careerLevel
                        centerSubText: Math.round(view.careerProgress * 100) + "%"
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 5
                        Text {
                            text: "CAREER RANK"
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                            font.weight: Font.Bold
                            font.letterSpacing: 1.4
                        }
                        Text {
                            text: view.careerTier.name
                            color: view.careerTier.color
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 26
                            font.weight: Font.Bold
                        }
                        Text {
                            Layout.fillWidth: true
                            text: Math.max(0, Math.ceil(view.xpForLevel(view.careerLevel + 1) - view.careerXp)).toLocaleString()
                                + " XP to level " + (view.careerLevel + 1)
                            color: LiquidTheme.textSecondary
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                        Text {
                            Layout.fillWidth: true
                            text: "Earned from playtime, clears, attempts, badges and streaks"
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 10
                            wrapMode: Text.WordWrap
                            maximumLineCount: 2
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }

        // Hero Banner — Total Time Played + Vault Showcase
        GlassSurface {
            Layout.fillWidth: true
            implicitHeight: Math.max(164, heroContent.implicitHeight + 42)
            radius: LiquidTheme.radiusHero
            elevation: 2
            enterIndex: 0
            accentGlow: Qt.rgba(LiquidTheme.accentCyan.r, LiquidTheme.accentCyan.g, LiquidTheme.accentCyan.b, 0.14)

            RowLayout {
                id: heroContent
                anchors.fill: parent
                anchors.margins: 22
                spacing: 22

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 8

                    RowLayout {
                        spacing: 8
                        Rectangle {
                            width: 8
                            height: 8
                            radius: 4
                            color: LiquidTheme.accentCyan
                        }
                        Text {
                            text: "TOTAL TIME PLAYED"
                            color: LiquidTheme.accentCyan
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                            font.weight: Font.Bold
                            font.letterSpacing: 1.5
                        }
                    }

                    RowLayout {
                        spacing: 10
                        AnimatedCounter {
                            targetValue: LifeBackend.totalHours
                            decimals: LifeBackend.totalHours < 10 ? 1 : 0
                            font.pixelSize: 46
                            font.weight: Font.Bold
                        }
                        Text {
                            text: "HOURS"
                            color: LiquidTheme.textSecondary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 17
                            font.weight: Font.DemiBold
                            font.letterSpacing: 1.2
                            Layout.alignment: Qt.AlignBottom
                            Layout.bottomMargin: 8
                        }
                    }

                    Flow {
                        Layout.fillWidth: true
                        spacing: 8

                        GlassSurface {
                            radius: LiquidTheme.radiusPill
                            elevation: 0
                            implicitWidth: eqDays.implicitWidth + 22
                            implicitHeight: 28
                            Row {
                                id: eqDays
                                anchors.centerIn: parent
                                spacing: 5
                                Text {
                                    text: LifeBackend.totalDays.toFixed(1) + " days"
                                    color: LiquidTheme.textPrimary
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    text: "equivalent"
                                    color: LiquidTheme.textMuted
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 12
                                }
                            }
                        }

                        GlassSurface {
                            radius: LiquidTheme.radiusPill
                            elevation: 0
                            implicitWidth: eqYears.implicitWidth + 22
                            implicitHeight: 28
                            Row {
                                id: eqYears
                                anchors.centerIn: parent
                                spacing: 5
                                Text {
                                    text: LifeBackend.totalYears.toFixed(2) + " years"
                                    color: LiquidTheme.textPrimary
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    text: "in GD"
                                    color: LiquidTheme.textMuted
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 12
                                }
                            }
                        }

                        GlassSurface {
                            radius: LiquidTheme.radiusPill
                            elevation: 0
                            implicitWidth: eqStreak.implicitWidth + 22
                            implicitHeight: 28
                            Row {
                                id: eqStreak
                                anchors.centerIn: parent
                                spacing: 5
                                LiquidIcon {
                                    name: "flame"
                                    size: 13
                                    color: LiquidTheme.accentAmber
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                                Text {
                                    text: LifeBackend.currentStreak + "d streak"
                                    color: LiquidTheme.textPrimary
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    anchors.verticalCenter: parent.verticalCenter
                                }
                            }
                        }
                    }
                }

                // Vault Showcase Shelf inside Hero
                ColumnLayout {
                    visible: view.width > 700
                    spacing: 8
                    Layout.alignment: Qt.AlignVCenter

                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "VAULT SHOWCASE"
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 10
                            font.weight: Font.Bold
                            font.letterSpacing: 1.0
                        }
                        Item { Layout.fillWidth: true }
                        LiquidButton {
                            compact: true
                            text: "Open Vault"
                            onClicked: view.navigateRequested(5)
                        }
                    }

                    Row {
                        spacing: 8
                        Repeater {
                            model: LifeBackend.showcaseBadges.length > 0 ? Math.min(4, LifeBackend.showcaseBadges.length) : 0
                            GlassSurface {
                                readonly property var sb: LifeBackend.showcaseBadges[index]
                                width: 62
                                height: 76
                                radius: LiquidTheme.radiusControl + 2
                                elevation: 0
                                interactive: true
                                onClicked: view.navigateRequested(5)

                                ColumnLayout {
                                    anchors.fill: parent
                                    anchors.margins: 6
                                    spacing: 3
                                    BadgeArtwork {
                                        Layout.alignment: Qt.AlignHCenter
                                        size: 42
                                        artType: sb.artType || "prism_focus"
                                        rarity: sb.rarity || "Common"
                                        unlocked: sb.unlocked !== false
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        horizontalAlignment: Text.AlignHCenter
                                        text: sb.name || ""
                                        color: LiquidTheme.textSecondary
                                        font.family: LiquidTheme.bodyFont
                                        font.pixelSize: 9
                                        elide: Text.ElideRight
                                    }
                                }
                            }
                        }

                        GlassSurface {
                            visible: LifeBackend.showcaseBadges.length === 0
                            width: 210
                            height: 76
                            radius: LiquidTheme.radiusControl + 2
                            elevation: 0
                            interactive: true
                            onClicked: view.navigateRequested(5)
                            Column {
                                anchors.centerIn: parent
                                spacing: 3
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "Vault Showcase"
                                    color: LiquidTheme.textPrimary
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "Unlock achievements to pin here"
                                    color: LiquidTheme.textMuted
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 11
                                }
                            }
                        }
                    }
                }
            }
        }

        // Primary 6 Stat Cards
        GridLayout {
            Layout.fillWidth: true
            columns: view.width >= 820 ? 3 : 2
            columnSpacing: LiquidTheme.gapGrid
            rowSpacing: LiquidTheme.gapGrid

            StatCard {
                Layout.fillWidth: true
                label: "Total Hours Played"
                value: LifeBackend.totalHours
                decimals: 1
                suffix: "h"
                subtitle: LifeBackend.formatDuration(LifeBackend.totalPlaytimeSec) + " active"
                iconName: "history"
                accent: LiquidTheme.accentCyan
                enterIndex: 1
                onClicked: view.navigateRequested(2)
            }

            StatCard {
                Layout.fillWidth: true
                label: "Total Deaths"
                value: LifeBackend.totalDeaths
                subtitle: LifeBackend.mostDeathsCount > 0 ? ("Peak: " + LifeBackend.mostDeathsCount + " on one level") : "Across all runs"
                iconName: "skull"
                accent: LiquidTheme.accentCoral
                enterIndex: 2
                onClicked: view.navigateRequested(1)
            }

            StatCard {
                Layout.fillWidth: true
                label: "Total Attempts"
                value: LifeBackend.totalAttempts
                subtitle: "Normal & Practice combined"
                iconName: "activity"
                accent: LiquidTheme.accentViolet
                enterIndex: 3
                onClicked: view.navigateRequested(1)
            }

            StatCard {
                Layout.fillWidth: true
                label: "Unique Levels Played"
                value: LifeBackend.uniqueLevels
                subtitle: "Tracked individual levels"
                iconName: "levels"
                accent: LiquidTheme.accentBlue
                enterIndex: 4
                onClicked: view.navigateRequested(1)
            }

            StatCard {
                Layout.fillWidth: true
                label: "Completed Levels"
                value: LifeBackend.completedLevels
                subtitle: LifeBackend.uniqueLevels > 0
                    ? (Math.round(100 * LifeBackend.completedLevels / LifeBackend.uniqueLevels) + "% clear rate")
                    : "Normal mode clears"
                iconName: "check"
                accent: LiquidTheme.accentEmerald
                enterIndex: 5
                onClicked: view.navigateRequested(1)
            }

            StatCard {
                Layout.fillWidth: true
                label: "Longest Session"
                valueText: LifeBackend.formatDuration(LifeBackend.longestSessionMinutes * 60)
                subtitle: "Avg session: " + LifeBackend.formatDuration(LifeBackend.avgSessionMinutes * 60)
                iconName: "flame"
                accent: LiquidTheme.accentAmber
                enterIndex: 6
                onClicked: view.navigateRequested(6)
            }
        }

        // Personal Highlights Header
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 2
            Text {
                text: "Personal Highlights"
                color: LiquidTheme.textPrimary
                font.family: LiquidTheme.displayFont
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }
            Item { Layout.fillWidth: true }
            LiquidButton {
                compact: true
                text: "Insights"
                onClicked: view.navigateRequested(3)
            }
            LiquidButton {
                compact: true
                text: "All Records"
                onClicked: view.navigateRequested(4)
            }
        }

        GridLayout {
            Layout.fillWidth: true
            columns: view.width >= 820 ? 3 : 2
            columnSpacing: LiquidTheme.gapGrid
            rowSpacing: LiquidTheme.gapGrid

            Repeater {
                model: [
                    { title: "Most Played Level", val: LifeBackend.mostPlayedLevel, sub: LifeBackend.mostPlayedHoursText + " logged", icon: "levels", accent: LiquidTheme.accentCyan },
                    { title: "Hardest Attempted", val: LifeBackend.hardestLevelAttempted, sub: "Highest difficulty entered", icon: "flame", accent: LiquidTheme.accentAmber },
                    { title: "Hardest Completed", val: LifeBackend.hardestLevelCompleted, sub: "Hardest beaten level", icon: "records", accent: LiquidTheme.accentEmerald },
                    { title: "Most Deaths (Level)", val: LifeBackend.mostDeathsLevel, sub: LifeBackend.mostDeathsCount.toLocaleString() + " deaths recorded", icon: "skull", accent: LiquidTheme.accentCoral },
                    { title: "Most Time Spent", val: LifeBackend.mostTimeLevel, sub: LifeBackend.mostTimeText + " invested", icon: "history", accent: LiquidTheme.accentBlue },
                    { title: "Total Completed", val: LifeBackend.completedLevels + " Levels", sub: "Hardest Demon: " + LifeBackend.hardestDemonCompleted, icon: "badges", accent: LiquidTheme.accentViolet }
                ]

                GlassSurface {
                    Layout.fillWidth: true
                    implicitHeight: 90
                    radius: LiquidTheme.radiusCard
                    elevation: 1
                    interactive: true
                    accentGlow: Qt.rgba(modelData.accent.r, modelData.accent.g, modelData.accent.b, 0.06)
                    onClicked: view.navigateRequested(1)

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 4

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                text: modelData.title.toUpperCase()
                                color: LiquidTheme.textMuted
                                font.family: LiquidTheme.bodyFont
                                font.pixelSize: 10
                                font.weight: Font.Bold
                                font.letterSpacing: 0.7
                                elide: Text.ElideRight
                            }
                            LiquidIcon {
                                name: modelData.icon
                                size: 13
                                color: modelData.accent
                            }
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.val
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 15
                            font.weight: Font.DemiBold
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.sub
                            color: LiquidTheme.textSecondary
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }

        // Concise Visual Overview Summary (7-Day Activity Bar + Heatmap)
        ActivityChart {
            Layout.fillWidth: true
            implicitHeight: 274
        }

        ContributionHeatmap {
            Layout.fillWidth: true
            implicitHeight: 192
        }
    }
}
