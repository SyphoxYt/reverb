import QtQuick
import QtQuick.Layouts
import Reverb.Life

GlassSurface {
    id: chartCard

    property int rangeMode: 0   // 0=7d, 1=30d, 2=12m, 3=All
    property int metricMode: 0  // 0=hours, 1=attempts, 2=deaths
    property var seriesData: []
    property int hoveredBar: -1
    property real growProgress: 1.0

    signal rangeChangedByUser(int rangeMode)

    radius: LiquidTheme.radiusHero
    elevation: 1

    function refreshSeries() {
        seriesData = LifeBackend.getActivitySeries(rangeMode)
        hoveredBar = -1
        if (Motion.reduced) {
            growProgress = 1.0
            chartCanvas.requestPaint()
        } else {
            growAnim.stop()
            growProgress = 0.0
            growAnim.start()
        }
    }

    onRangeModeChanged: refreshSeries()
    onMetricModeChanged: {
        if (!Motion.reduced) {
            growAnim.stop()
            growProgress = 0.15
            growAnim.start()
        } else {
            chartCanvas.requestPaint()
        }
    }

    Connections {
        target: LifeBackend
        function onDataUpdated() { chartCard.refreshSeries() }
    }
    Connections {
        target: LiquidTheme
        function onThemeNameChanged() { chartCanvas.requestPaint() }
        function onCustomAccentChanged() { chartCanvas.requestPaint() }
    }

    Component.onCompleted: refreshSeries()

    NumberAnimation {
        id: growAnim
        target: chartCard
        property: "growProgress"
        to: 1.0
        duration: Motion.chartGrow
        easing.type: Motion.easeQuint
    }

    onGrowProgressChanged: chartCanvas.requestPaint()

    function metricValue(pt) {
        if (!pt) return 0
        if (metricMode === 1) return Number(pt.attempts || 0)
        if (metricMode === 2) return Number(pt.deaths || 0)
        return Number(pt.hours || 0)
    }

    function formatMetric(v) {
        if (metricMode === 1) return Math.round(v).toLocaleString() + " att"
        if (metricMode === 2) return Math.round(v).toLocaleString() + " deaths"
        if (v < 1.0) return Math.round(v * 60) + " min"
        return v.toFixed(1) + " hrs"
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            spacing: 10

            ColumnLayout {
                spacing: 2
                Text {
                    text: "Activity Timeline"
                    color: LiquidTheme.textPrimary
                    font.family: LiquidTheme.displayFont
                    font.pixelSize: 16
                    font.weight: Font.DemiBold
                }
                Text {
                    text: metricMode === 0 ? "Active gameplay hours across periods"
                        : (metricMode === 1 ? "Normal & practice attempts logged" : "Deaths recorded per interval")
                    color: LiquidTheme.textMuted
                    font.family: LiquidTheme.bodyFont
                    font.pixelSize: 12
                }
            }

            Item { Layout.fillWidth: true }

            // Metric selector pills
            GlassSurface {
                radius: LiquidTheme.radiusPill
                elevation: 0
                implicitHeight: 32
                implicitWidth: metricRow.implicitWidth + 8

                Row {
                    id: metricRow
                    anchors.centerIn: parent
                    spacing: 4
                    Repeater {
                        model: ["Hours", "Attempts", "Deaths"]
                        LiquidButton {
                            compact: true
                            text: modelData
                            active: chartCard.metricMode === index
                            onClicked: chartCard.metricMode = index
                        }
                    }
                }
            }

            // Time range selector pills
            GlassSurface {
                radius: LiquidTheme.radiusPill
                elevation: 0
                implicitHeight: 32
                implicitWidth: rangeRow.implicitWidth + 8

                Row {
                    id: rangeRow
                    anchors.centerIn: parent
                    spacing: 4
                    Repeater {
                        model: ["7D", "30D", "12M", "All"]
                        LiquidButton {
                            compact: true
                            text: modelData
                            active: chartCard.rangeMode === index
                            onClicked: {
                                chartCard.rangeMode = index
                                chartCard.rangeChangedByUser(index)
                            }
                        }
                    }
                }
            }
        }

        // Chart drawing surface
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: 200

            Canvas {
                id: chartCanvas
                anchors.fill: parent
                antialiasing: true

                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()

                onPaint: {
                    var ctx = getContext("2d")
                    ctx.reset()
                    ctx.clearRect(0, 0, width, height)

                    var data = chartCard.seriesData || []
                    var padLeft = 42
                    var padRight = 14
                    var padTop = 16
                    var padBottom = 26
                    var plotW = Math.max(20, width - padLeft - padRight)
                    var plotH = Math.max(20, height - padTop - padBottom)

                    var maxVal = 0.001
                    for (var i = 0; i < data.length; i++) {
                        var v = chartCard.metricValue(data[i])
                        if (v > maxVal) maxVal = v
                    }
                    if (chartCard.metricMode === 0 && maxVal < 1.0) maxVal = 1.0
                    if (chartCard.metricMode !== 0 && maxVal < 10) maxVal = 10

                    // Horizontal subtle glass grid lines
                    ctx.font = "11px 'Segoe UI'"
                    for (var g = 0; g <= 3; g++) {
                        var y = padTop + (plotH * g) / 3.0
                        ctx.strokeStyle = LiquidTheme.isArctic ? "rgba(15,23,42,0.10)" : "rgba(255,255,255,0.06)"
                        ctx.lineWidth = 1
                        ctx.beginPath()
                        ctx.moveTo(padLeft, y)
                        ctx.lineTo(padLeft + plotW, y)
                        ctx.stroke()

                        var tickVal = maxVal * (1.0 - g / 3.0)
                        var lbl = chartCard.metricMode === 0
                            ? (tickVal >= 10 ? tickVal.toFixed(0) + "h" : tickVal.toFixed(1) + "h")
                            : Math.round(tickVal).toString()
                        ctx.fillStyle = LiquidTheme.textMuted.toString()
                        ctx.textAlign = "right"
                        ctx.fillText(lbl, padLeft - 8, y + 4)
                    }

                    if (data.length === 0) {
                        ctx.fillStyle = LiquidTheme.textMuted.toString()
                        ctx.textAlign = "center"
                        ctx.font = "13px 'Segoe UI'"
                        ctx.fillText("No gameplay sessions recorded for this period yet", padLeft + plotW / 2, padTop + plotH / 2)
                        return
                    }

                    var slotW = plotW / data.length
                    var barW = Math.max(4, Math.min(28, slotW * 0.62))
                    var labelStep = data.length > 16 ? Math.ceil(data.length / 8) : 1

                    var accentStart = chartCard.metricMode === 2 ? LiquidTheme.accentCoral.toString()
                                    : (chartCard.metricMode === 1 ? LiquidTheme.accentViolet.toString() : LiquidTheme.accentCyan.toString())
                    var accentEnd   = chartCard.metricMode === 2 ? Qt.rgba(LiquidTheme.accentCoral.r, LiquidTheme.accentCoral.g, LiquidTheme.accentCoral.b, 0.22).toString()
                                    : (chartCard.metricMode === 1 ? Qt.rgba(LiquidTheme.accentViolet.r, LiquidTheme.accentViolet.g, LiquidTheme.accentViolet.b, 0.22).toString() : Qt.rgba(LiquidTheme.accentBlue.r, LiquidTheme.accentBlue.g, LiquidTheme.accentBlue.b, 0.24).toString())

                    for (var j = 0; j < data.length; j++) {
                        var pt = data[j]
                        var val = chartCard.metricValue(pt)
                        var ratio = Math.min(1.0, val / maxVal) * chartCard.growProgress
                        var bh = val > 0 ? Math.max(3, ratio * plotH) : 2
                        var bx = padLeft + j * slotW + (slotW - barW) / 2
                        var by = padTop + plotH - bh
                        var r = Math.min(barW / 2, 6, bh / 2)

                        var isHov = (j === chartCard.hoveredBar)
                        var grad = ctx.createLinearGradient(0, by, 0, padTop + plotH)
                        grad.addColorStop(0.0, isHov ? "#FFFFFF" : accentStart)
                        grad.addColorStop(0.2, accentStart)
                        grad.addColorStop(1.0, accentEnd)

                        ctx.fillStyle = val > 0 ? grad : (LiquidTheme.isArctic ? "rgba(15,23,42,0.08)" : "rgba(255,255,255,0.06)")
                        ctx.beginPath()
                        ctx.roundedRect(bx, by, barW, bh, r, r)
                        ctx.fill()

                        if (isHov) {
                            ctx.strokeStyle = LiquidTheme.textPrimary.toString()
                            ctx.lineWidth = 1.2
                            ctx.stroke()
                        }

                        if (j % labelStep === 0 || j === data.length - 1) {
                            ctx.fillStyle = isHov ? LiquidTheme.textPrimary.toString() : LiquidTheme.textMuted.toString()
                            ctx.textAlign = "center"
                            ctx.font = "10px 'Segoe UI'"
                            ctx.fillText(pt.label || "", bx + barW / 2, height - 6)
                        }
                    }
                }
            }

            MouseArea {
                anchors.fill: parent
                hoverEnabled: true
                onPositionChanged: function(mouse) {
                    var data = chartCard.seriesData || []
                    var padLeft = 42
                    var padRight = 14
                    var plotW = Math.max(1, width - padLeft - padRight)
                    if (data.length === 0 || mouse.x < padLeft || mouse.x > width - padRight) {
                        if (chartCard.hoveredBar !== -1) {
                            chartCard.hoveredBar = -1
                            chartCanvas.requestPaint()
                        }
                        return
                    }
                    var idx = Math.floor(((mouse.x - padLeft) / plotW) * data.length)
                    idx = Math.max(0, Math.min(data.length - 1, idx))
                    if (chartCard.hoveredBar !== idx) {
                        chartCard.hoveredBar = idx
                        chartCanvas.requestPaint()
                    }
                }
                onExited: {
                    chartCard.hoveredBar = -1
                    chartCanvas.requestPaint()
                }
            }

            // Glass hover tooltip
            GlassSurface {
                visible: chartCard.hoveredBar >= 0 && chartCard.hoveredBar < chartCard.seriesData.length
                elevation: 3
                radius: 11
                width: tipCol.implicitWidth + 22
                height: tipCol.implicitHeight + 14
                x: {
                    var data = chartCard.seriesData || []
                    if (data.length === 0 || chartCard.hoveredBar < 0) return 0
                    var slotW = (parent.width - 56) / data.length
                    var rawX = 42 + (chartCard.hoveredBar + 0.5) * slotW - width / 2
                    return Math.max(8, Math.min(parent.width - width - 8, rawX))
                }
                y: 4

                ColumnLayout {
                    id: tipCol
                    anchors.centerIn: parent
                    spacing: 2
                    property var item: (chartCard.hoveredBar >= 0 && chartCard.hoveredBar < chartCard.seriesData.length)
                        ? chartCard.seriesData[chartCard.hoveredBar] : null

                    Text {
                        text: tipCol.item ? (tipCol.item.date || tipCol.item.label || "") : ""
                        color: LiquidTheme.textSecondary
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 10
                        font.weight: Font.DemiBold
                    }
                    Text {
                        text: tipCol.item ? chartCard.formatMetric(chartCard.metricValue(tipCol.item)) : ""
                        color: LiquidTheme.textPrimary
                        font.family: LiquidTheme.displayFont
                        font.pixelSize: 13
                        font.weight: Font.Bold
                    }
                }
            }
        }
    }
}
