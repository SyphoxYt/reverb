import QtQuick
import Reverb.Life

// Circular progress ring. Drawn with a Canvas that only repaints when the
// animated value, size or colours change, so it costs nothing while idle.
Item {
    id: ring

    property real value: 0.0          // 0..1
    property real thickness: 8
    property color color: LiquidTheme.accentCyan
    property color trackColor: Qt.rgba(1, 1, 1, LiquidTheme.isArctic ? 0.18 : 0.08)
    property string centerText: ""
    property string centerSubText: ""

    implicitWidth: 92
    implicitHeight: 92

    property real shown: 0.0
    Behavior on shown {
        enabled: !Motion.reduced
        NumberAnimation { duration: Motion.standard + 450; easing.type: Easing.OutCubic }
    }
    Component.onCompleted: shown = Math.max(0, Math.min(1, value))
    onValueChanged: shown = Math.max(0, Math.min(1, value))

    onShownChanged: canvas.requestPaint()
    onColorChanged: canvas.requestPaint()
    onTrackColorChanged: canvas.requestPaint()
    onWidthChanged: canvas.requestPaint()
    onHeightChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        anchors.fill: parent
        renderStrategy: Canvas.Cooperative
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var size = Math.min(width, height)
            var r = (size - ring.thickness) / 2
            var cx = width / 2
            var cy = height / 2
            ctx.lineCap = "round"
            ctx.lineWidth = ring.thickness

            ctx.strokeStyle = ring.trackColor
            ctx.beginPath()
            ctx.arc(cx, cy, r, 0, Math.PI * 2)
            ctx.stroke()

            if (ring.shown > 0.001) {
                var start = -Math.PI / 2
                var end = start + Math.PI * 2 * ring.shown
                // Soft glow pass under the main arc.
                ctx.strokeStyle = Qt.rgba(ring.color.r, ring.color.g, ring.color.b, 0.22)
                ctx.lineWidth = ring.thickness + 6
                ctx.beginPath()
                ctx.arc(cx, cy, r, start, end)
                ctx.stroke()

                ctx.strokeStyle = ring.color
                ctx.lineWidth = ring.thickness
                ctx.beginPath()
                ctx.arc(cx, cy, r, start, end)
                ctx.stroke()
            }
        }
    }

    Column {
        anchors.centerIn: parent
        spacing: 0
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: ring.centerText.length > 0
            text: ring.centerText
            color: LiquidTheme.textPrimary
            font.family: LiquidTheme.displayFont
            font.pixelSize: Math.max(12, ring.height * 0.22)
            font.weight: Font.Bold
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: ring.centerSubText.length > 0
            text: ring.centerSubText
            color: LiquidTheme.textMuted
            font.family: LiquidTheme.bodyFont
            font.pixelSize: Math.max(9, ring.height * 0.11)
            font.weight: Font.DemiBold
        }
    }
}
