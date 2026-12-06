import QtQuick
import QtQuick.Layouts
import Reverb.Life

Flickable {
    id: insightsView
    contentWidth: width
    contentHeight: col.implicitHeight + 36
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    property var insights: []
    property var comparison: ({ hasData: false, weekdays: [], topLevels: [] })

    function refresh() {
        insights = LifeBackend.getInsightsList()
        comparison = LifeBackend.getInsightsComparison()
        wdCanvas.requestPaint()
    }

    Component.onCompleted: refresh()
    Connections {
        target: LifeBackend
        function onDataUpdated() { insightsView.refresh() }
    }
    Connections {
        target: LiquidTheme
        function onThemeNameChanged() { wdCanvas.requestPaint() }
        function onCustomAccentChanged() { wdCanvas.requestPaint() }
    }

    ColumnLayout {
        id: col
        width: insightsView.width - 8
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 14

        // Insights Header
        GlassSurface {
            Layout.fillWidth: true
            implicitHeight: 84
            radius: LiquidTheme.radiusHero
            elevation: 2
            accentGlow: Qt.rgba(LiquidTheme.accentCyan.r, LiquidTheme.accentCyan.g, LiquidTheme.accentCyan.b, 0.14)

            RowLayout {
                anchors.fill: parent
                anchors.margins: 18
                spacing: 16

                Rectangle {
                    width: 42
                    height: 42
                    radius: Math.max(8, LiquidTheme.radiusControl)
                    gradient: Gradient {
                        GradientStop { position: 0.0; color: LiquidTheme.accentCyan }
                        GradientStop { position: 1.0; color: LiquidTheme.accentBlue }
                    }
                    LiquidIcon {
                        anchors.centerIn: parent
                        name: "insights"
                        size: 20
                        color: "#FFFFFF"
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Text {
                        text: "Gameplay Analytics & Personal Insights"
                        color: LiquidTheme.textPrimary
                        font.family: LiquidTheme.displayFont
                        font.pixelSize: 17
                        font.weight: Font.Bold
                    }
                    Text {
                        text: "Period comparisons, habit patterns, mode splits, and efficiency computed from real Geometry Dash runs."
                        color: LiquidTheme.textSecondary
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 12
                        wrapMode: Text.WordWrap
                        Layout.fillWidth: true
                    }
                }
            }
        }

        // Performance & Period Comparison Row (visible when data exists)
        GridLayout {
            visible: comparison.hasData === true
            Layout.fillWidth: true
            columns: insightsView.width >= 760 ? 3 : 2
            columnSpacing: LiquidTheme.gapGrid
            rowSpacing: LiquidTheme.gapGrid

            // Weekly Delta Card
            GlassSurface {
                Layout.fillWidth: true
                implicitHeight: 118
                radius: LiquidTheme.radiusCard
                elevation: 1
                accentGlow: Qt.rgba(LiquidTheme.accentEmerald.r, LiquidTheme.accentEmerald.g, LiquidTheme.accentEmerald.b, 0.08)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 15
                    spacing: 4
                    Text {
                        text: "THIS 7 DAYS VS PREVIOUS 7"
                        color: LiquidTheme.textMuted
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 10
                        font.weight: Font.Bold
                        font.letterSpacing: 0.8
                    }
                    Text {
                        property real d: Number(comparison.weekDeltaPct || 0)
                        text: (d >= 0 ? "+" : "") + Math.round(d) + "% Playtime"
                        color: d >= 0 ? LiquidTheme.accentEmerald : LiquidTheme.accentCoral
                        font.family: LiquidTheme.displayFont
                        font.pixelSize: 20
                        font.weight: Font.Bold
                    }
                    Text {
                        text: "Recent: " + (comparison.last7Text || "0m") + " (" + (comparison.last7Attempts || 0) + " att) · Prior: " + (comparison.prev7Text || "0m")
                        color: LiquidTheme.textSecondary
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
            }

            // Normal vs Practice Split Card
            GlassSurface {
                Layout.fillWidth: true
                implicitHeight: 118
                radius: LiquidTheme.radiusCard
                elevation: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 15
                    spacing: 6
                    Text {
                        text: "NORMAL VS PRACTICE SPLIT"
                        color: LiquidTheme.textMuted
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 10
                        font.weight: Font.Bold
                        font.letterSpacing: 0.8
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: Math.round((comparison.normalShare || 0) * 100) + "% Normal"
                            color: LiquidTheme.accentCyan
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 15
                            font.weight: Font.Bold
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: Math.round((1.0 - (comparison.normalShare || 0)) * 100) + "% Practice"
                            color: LiquidTheme.accentViolet
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 13
                            font.weight: Font.DemiBold
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        height: 7
                        radius: 3.5
                        color: LiquidTheme.accentViolet
                        Rectangle {
                            height: parent.height
                            width: parent.width * Math.max(0.0, Math.min(1.0, Number(comparison.normalShare || 0)))
                            radius: 3.5
                            color: LiquidTheme.accentCyan
                        }
                    }
                    Text {
                        text: "Normal: " + (comparison.normalText || "0s") + "  ·  Practice: " + (comparison.practiceText || "0s")
                        color: LiquidTheme.textSecondary
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 11
                    }
                }
            }

            // Efficiency Metrics Card
            GlassSurface {
                Layout.fillWidth: true
                implicitHeight: 118
                radius: LiquidTheme.radiusCard
                elevation: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 15
                    spacing: 4
                    Text {
                        text: "EFFICIENCY & PERSISTENCE"
                        color: LiquidTheme.textMuted
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 10
                        font.weight: Font.Bold
                        font.letterSpacing: 0.8
                    }
                    Text {
                        text: Math.round(comparison.deathsPerHour || 0) + " deaths / hr"
                        color: LiquidTheme.textPrimary
                        font.family: LiquidTheme.displayFont
                        font.pixelSize: 20
                        font.weight: Font.Bold
                    }
                    Text {
                        text: "Avg " + Number(comparison.avgAttemptsPerSession || 0).toFixed(1) + " att/session · " + Math.round(comparison.completionRatePct || 0) + "% clear rate"
                        color: LiquidTheme.textSecondary
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 11
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
            }
        }

        // Selective Charts Row: Weekday Habit Chart + Top Levels Breakdown
        GridLayout {
            visible: comparison.hasData === true
            Layout.fillWidth: true
            columns: insightsView.width >= 780 ? 2 : 1
            columnSpacing: LiquidTheme.gapGrid
            rowSpacing: LiquidTheme.gapGrid

            // Weekday Playtime Distribution Chart
            GlassSurface {
                Layout.fillWidth: true
                implicitHeight: 224
                radius: LiquidTheme.radiusHero
                elevation: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10

                    ColumnLayout {
                        spacing: 1
                        Text {
                            text: "Weekday Activity Rhythm"
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                        }
                        Text {
                            text: "Cumulative playtime grouped by day of week"
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                        }
                    }

                    Canvas {
                        id: wdCanvas
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        antialiasing: true
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()
                        onPaint: {
                            var ctx = getContext("2d")
                            ctx.reset()
                            ctx.clearRect(0, 0, width, height)
                            var wds = comparison.weekdays || []
                            if (wds.length === 0) return

                            var maxH = 0.05
                            for (var i = 0; i < wds.length; i++) {
                                maxH = Math.max(maxH, Number(wds[i].hours || 0))
                            }
                            var padX = 16
                            var padTop = 18
                            var padBot = 24
                            var plotW = Math.max(20, width - padX * 2)
                            var plotH = Math.max(20, height - padTop - padBot)
                            var slotW = plotW / wds.length
                            var barW = Math.min(28, slotW * 0.56)

                            for (var j = 0; j < wds.length; j++) {
                                var hrs = Number(wds[j].hours || 0)
                                var bh = hrs > 0 ? Math.max(4, (hrs / maxH) * plotH) : 3
                                var bx = padX + j * slotW + (slotW - barW) / 2
                                var by = padTop + plotH - bh

                                var grad = ctx.createLinearGradient(0, by, 0, padTop + plotH)
                                grad.addColorStop(0.0, LiquidTheme.accentCyan.toString())
                                grad.addColorStop(1.0, Qt.rgba(LiquidTheme.accentViolet.r, LiquidTheme.accentViolet.g, LiquidTheme.accentViolet.b, 0.30).toString())

                                ctx.fillStyle = hrs > 0 ? grad : (LiquidTheme.isArctic ? "rgba(15,23,42,0.08)" : "rgba(255,255,255,0.07)")
                                ctx.beginPath()
                                ctx.roundedRect(bx, by, barW, bh, 5, 5)
                                ctx.fill()

                                ctx.fillStyle = LiquidTheme.textMuted.toString()
                                ctx.textAlign = "center"
                                ctx.font = "11px 'Segoe UI'"
                                ctx.fillText(wds[j].label || "", bx + barW / 2, height - 5)

                                if (hrs > 0) {
                                    ctx.fillStyle = LiquidTheme.textSecondary.toString()
                                    ctx.font = "10px 'Segoe UI'"
                                    ctx.fillText(wds[j].durationText || "", bx + barW / 2, Math.max(11, by - 5))
                                }
                            }
                        }
                    }
                }
            }

            // Top Invested Levels Comparison
            GlassSurface {
                Layout.fillWidth: true
                implicitHeight: 224
                radius: LiquidTheme.radiusHero
                elevation: 1

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 16
                    spacing: 10

                    ColumnLayout {
                        spacing: 1
                        Text {
                            text: "Top Level Investment"
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                        }
                        Text {
                            text: "Share of playtime & PB progress across your most-played levels"
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                        }
                    }

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 8

                        Repeater {
                            model: comparison.topLevels || []
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3
                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        Layout.fillWidth: true
                                        text: modelData.name + "  (" + modelData.difficulty + ")"
                                        color: LiquidTheme.textPrimary
                                        font.family: LiquidTheme.bodyFont
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        text: modelData.durationText + " · PB " + Math.round(modelData.bestPct) + "%"
                                        color: modelData.completed ? LiquidTheme.accentEmerald : LiquidTheme.accentCyan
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
                                        width: parent.width * Math.max(0.04, Math.min(1.0, (modelData.bestPct || 0) / 100.0))
                                        radius: 2.5
                                        color: LiquidTheme.difficultyColor(modelData.difficulty, modelData.isDemon)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }

        // Insight Observation Cards
        GridLayout {
            Layout.fillWidth: true
            columns: insightsView.width >= 760 ? 2 : 1
            columnSpacing: LiquidTheme.gapGrid
            rowSpacing: LiquidTheme.gapGrid

            Repeater {
                model: insightsView.insights

                GlassSurface {
                    Layout.fillWidth: true
                    implicitHeight: 122
                    radius: LiquidTheme.radiusHero
                    elevation: 1
                    interactive: true
                    enterIndex: index
                    accentGlow: Qt.rgba(LiquidTheme.accentBlue.r, LiquidTheme.accentBlue.g, LiquidTheme.accentBlue.b, hovered ? 0.14 : 0.04)

                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 18
                        spacing: 5

                        Text {
                            text: modelData.title.toUpperCase()
                            color: LiquidTheme.accentCyan
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 10
                            font.weight: Font.Bold
                            font.letterSpacing: 1.0
                        }

                        Text {
                            Layout.fillWidth: true
                            text: modelData.headline
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 20
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }

                        Text {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            text: modelData.detail
                            color: LiquidTheme.textSecondary
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 12
                            wrapMode: Text.WordWrap
                        }
                    }
                }
            }
        }
    }
}
