import QtQuick
import QtQuick.Layouts
import Reverb.Life

Flickable {
    id: activityView
    contentWidth: width
    contentHeight: col.implicitHeight + 36
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    property var milestones: []

    function refresh() {
        milestones = LifeBackend.getMilestonesList()
    }

    Component.onCompleted: refresh()
    Connections {
        target: LifeBackend
        function onDataUpdated() { activityView.refresh() }
    }

    ColumnLayout {
        id: col
        width: activityView.width - 8
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 16

        // Session & Streak Summary Strip
        GridLayout {
            Layout.fillWidth: true
            columns: activityView.width >= 760 ? 4 : 2
            columnSpacing: LiquidTheme.gapGrid
            rowSpacing: LiquidTheme.gapGrid

            StatCard {
                Layout.fillWidth: true
                label: "Average Session"
                valueText: LifeBackend.formatDuration(LifeBackend.avgSessionMinutes * 60)
                iconName: "history"
                accent: LiquidTheme.accentCyan
                enterIndex: 0
            }
            StatCard {
                Layout.fillWidth: true
                label: "Longest Session"
                valueText: LifeBackend.formatDuration(LifeBackend.longestSessionMinutes * 60)
                iconName: "activity"
                accent: LiquidTheme.accentBlue
                enterIndex: 1
            }
            StatCard {
                Layout.fillWidth: true
                label: "Current Streak"
                value: LifeBackend.currentStreak
                suffix: " days"
                iconName: "flame"
                accent: LiquidTheme.accentAmber
                enterIndex: 2
            }
            StatCard {
                Layout.fillWidth: true
                label: "Longest Streak"
                value: LifeBackend.longestStreak
                suffix: " days"
                iconName: "records"
                accent: LiquidTheme.accentEmerald
                enterIndex: 3
            }
        }

        ActivityChart {
            Layout.fillWidth: true
            implicitHeight: 300
        }

        ContributionHeatmap {
            Layout.fillWidth: true
            implicitHeight: 204
        }

        Text {
            text: "Playtime & Effort Milestones"
            color: LiquidTheme.textPrimary
            font.family: LiquidTheme.displayFont
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }

        GridLayout {
            Layout.fillWidth: true
            columns: activityView.width >= 760 ? 3 : 2
            columnSpacing: LiquidTheme.gapGrid
            rowSpacing: LiquidTheme.gapGrid

            Repeater {
                model: activityView.milestones

                GlassSurface {
                    Layout.fillWidth: true
                    implicitHeight: 88
                    radius: LiquidTheme.radiusCard
                    elevation: modelData.reached ? 2 : 0
                    accentGlow: modelData.reached ? Qt.rgba(0.28, 0.87, 0.55, 0.10) : Qt.rgba(0, 0, 0, 0)

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 14
                        spacing: 6

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                text: modelData.title
                                color: LiquidTheme.textPrimary
                                font.family: LiquidTheme.displayFont
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                            }
                            Text {
                                text: modelData.valueText
                                color: modelData.reached ? LiquidTheme.accentEmerald : LiquidTheme.accentCyan
                                font.family: LiquidTheme.bodyFont
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 5
                            radius: 2.5
                            color: Qt.rgba(1, 1, 1, 0.08)

                            Rectangle {
                                height: parent.height
                                width: parent.width * Math.max(0.0, Math.min(1.0, modelData.progress || 0))
                                radius: 2.5
                                color: modelData.reached ? LiquidTheme.accentEmerald : LiquidTheme.accentCyan
                            }
                        }

                        Text {
                            text: modelData.subtitle
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                            elide: Text.ElideRight
                        }
                    }
                }
            }
        }
    }
}
