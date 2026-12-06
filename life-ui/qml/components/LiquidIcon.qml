import QtQuick
import Reverb.Life

Item {
    id: iconRoot
    property string name: "spark"
    property real size: 18
    property color color: LiquidTheme.textPrimary
    property real strokeWidth: 1.75

    implicitWidth: size
    implicitHeight: size

    onNameChanged: canvas.requestPaint()
    onColorChanged: canvas.requestPaint()
    onSizeChanged: canvas.requestPaint()
    onStrokeWidthChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        anchors.fill: parent
        antialiasing: true
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.clearRect(0, 0, width, height)

            var s = Math.min(width, height) / 24.0
            ctx.save()
            ctx.scale(s, s)
            ctx.strokeStyle = iconRoot.color
            ctx.fillStyle = iconRoot.color
            ctx.lineWidth = iconRoot.strokeWidth
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            var n = iconRoot.name
            if (n === "overview") {
                // Rounded 2x2 grid
                ctx.beginPath()
                ctx.roundedRect(3.5, 3.5, 7, 7, 2, 2)
                ctx.roundedRect(13.5, 3.5, 7, 7, 2, 2)
                ctx.roundedRect(3.5, 13.5, 7, 7, 2, 2)
                ctx.roundedRect(13.5, 13.5, 7, 7, 2, 2)
                ctx.stroke()
            } else if (n === "levels") {
                // Layered stack
                ctx.beginPath()
                ctx.moveTo(12, 3.5)
                ctx.lineTo(20.5, 8)
                ctx.lineTo(12, 12.5)
                ctx.lineTo(3.5, 8)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(4, 12.5)
                ctx.lineTo(12, 16.75)
                ctx.lineTo(20, 12.5)
                ctx.moveTo(4, 16.75)
                ctx.lineTo(12, 21)
                ctx.lineTo(20, 16.75)
                ctx.stroke()
            } else if (n === "activity") {
                // Pulse waveform
                ctx.beginPath()
                ctx.moveTo(2.5, 12.5)
                ctx.lineTo(6.5, 12.5)
                ctx.lineTo(9.5, 5)
                ctx.lineTo(14.5, 19)
                ctx.lineTo(17.5, 12.5)
                ctx.lineTo(21.5, 12.5)
                ctx.stroke()
            } else if (n === "records") {
                // Crown / trophy crest
                ctx.beginPath()
                ctx.moveTo(7, 4.5)
                ctx.lineTo(17, 4.5)
                ctx.lineTo(16.2, 11.5)
                ctx.quadraticCurveTo(16, 15.5, 12, 16.2)
                ctx.quadraticCurveTo(8, 15.5, 7.8, 11.5)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(7, 6.5)
                ctx.lineTo(4.2, 6.5)
                ctx.quadraticCurveTo(3.5, 11, 7.2, 11.5)
                ctx.moveTo(17, 6.5)
                ctx.lineTo(19.8, 6.5)
                ctx.quadraticCurveTo(20.5, 11, 16.8, 11.5)
                ctx.moveTo(12, 16.2)
                ctx.lineTo(12, 19.8)
                ctx.moveTo(8, 20)
                ctx.lineTo(16, 20)
                ctx.stroke()
            } else if (n === "badges") {
                // Faceted hexagon shield with star core
                ctx.beginPath()
                ctx.moveTo(12, 3)
                ctx.lineTo(19.5, 7.2)
                ctx.lineTo(19.5, 16.8)
                ctx.lineTo(12, 21)
                ctx.lineTo(4.5, 16.8)
                ctx.lineTo(4.5, 7.2)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(12, 8)
                ctx.lineTo(13.4, 10.6)
                ctx.lineTo(16, 12)
                ctx.lineTo(13.4, 13.4)
                ctx.lineTo(12, 16)
                ctx.lineTo(10.6, 13.4)
                ctx.lineTo(8, 12)
                ctx.lineTo(10.6, 10.6)
                ctx.closePath()
                ctx.fill()
            } else if (n === "history") {
                // Clock dial
                ctx.beginPath()
                ctx.arc(12, 12, 8.5, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(12, 7.2)
                ctx.lineTo(12, 12.2)
                ctx.lineTo(15.8, 14.4)
                ctx.stroke()
            } else if (n === "insights") {
                // Four-point Liquid prism sparkle + secondary orbit
                ctx.beginPath()
                ctx.moveTo(12, 3.2)
                ctx.quadraticCurveTo(12.6, 11.4, 20.8, 12)
                ctx.quadraticCurveTo(12.6, 12.6, 12, 20.8)
                ctx.quadraticCurveTo(11.4, 12.6, 3.2, 12)
                ctx.quadraticCurveTo(11.4, 11.4, 12, 3.2)
                ctx.closePath()
                ctx.stroke()
            } else if (n === "settings") {
                // Sliders / tuning controls
                ctx.beginPath()
                ctx.moveTo(4, 7)
                ctx.lineTo(14, 7)
                ctx.moveTo(18, 7)
                ctx.lineTo(20, 7)
                ctx.moveTo(4, 12)
                ctx.lineTo(7, 12)
                ctx.moveTo(11, 12)
                ctx.lineTo(20, 12)
                ctx.moveTo(4, 17)
                ctx.lineTo(15, 17)
                ctx.moveTo(19, 17)
                ctx.lineTo(20, 17)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(16, 7, 2, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(9, 12, 2, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(17, 17, 2, 0, Math.PI * 2)
                ctx.stroke()
            } else if (n === "search") {
                ctx.beginPath()
                ctx.arc(10.8, 10.8, 6.3, 0, Math.PI * 2)
                ctx.moveTo(15.6, 15.6)
                ctx.lineTo(20, 20)
                ctx.stroke()
            } else if (n === "close") {
                ctx.beginPath()
                ctx.moveTo(6.5, 6.5)
                ctx.lineTo(17.5, 17.5)
                ctx.moveTo(17.5, 6.5)
                ctx.lineTo(6.5, 17.5)
                ctx.stroke()
            } else if (n === "minimize") {
                ctx.beginPath()
                ctx.moveTo(5.5, 12.5)
                ctx.lineTo(18.5, 12.5)
                ctx.stroke()
            } else if (n === "maximize") {
                ctx.beginPath()
                ctx.roundedRect(5.5, 5.5, 13, 13, 2.5, 2.5)
                ctx.stroke()
            } else if (n === "check") {
                ctx.beginPath()
                ctx.moveTo(5, 12.5)
                ctx.lineTo(9.8, 17.2)
                ctx.lineTo(19, 7.2)
                ctx.stroke()
            } else if (n === "flame") {
                ctx.beginPath()
                ctx.moveTo(12, 3)
                ctx.bezierCurveTo(16.5, 7.5, 19, 11.2, 18.2, 15.2)
                ctx.bezierCurveTo(17.5, 18.7, 14.8, 20.8, 12, 20.8)
                ctx.bezierCurveTo(9.2, 20.8, 6.5, 18.7, 5.8, 15.2)
                ctx.bezierCurveTo(5.1, 11.8, 7.8, 8.8, 9.5, 7.2)
                ctx.bezierCurveTo(9.5, 9.5, 11, 10.5, 12, 10.5)
                ctx.bezierCurveTo(13, 8.2, 12.4, 5.2, 12, 3)
                ctx.closePath()
                ctx.stroke()
            } else if (n === "skull") {
                // Minimal geometric death crest
                ctx.beginPath()
                ctx.arc(12, 10.5, 6.5, Math.PI * 0.78, Math.PI * 0.22, false)
                ctx.lineTo(15.2, 17.2)
                ctx.lineTo(15.2, 19.5)
                ctx.lineTo(8.8, 19.5)
                ctx.lineTo(8.8, 17.2)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(9.8, 11, 1.1, 0, Math.PI * 2)
                ctx.arc(14.2, 11, 1.1, 0, Math.PI * 2)
                ctx.fill()
            } else if (n === "export") {
                ctx.beginPath()
                ctx.moveTo(12, 15)
                ctx.lineTo(12, 4.5)
                ctx.moveTo(8, 8.5)
                ctx.lineTo(12, 4.5)
                ctx.lineTo(16, 8.5)
                ctx.moveTo(5, 15.5)
                ctx.lineTo(5, 19.5)
                ctx.lineTo(19, 19.5)
                ctx.lineTo(19, 15.5)
                ctx.stroke()
            } else if (n === "import") {
                ctx.beginPath()
                ctx.moveTo(12, 4.5)
                ctx.lineTo(12, 15)
                ctx.moveTo(8, 11)
                ctx.lineTo(12, 15)
                ctx.lineTo(16, 11)
                ctx.moveTo(5, 15.5)
                ctx.lineTo(5, 19.5)
                ctx.lineTo(19, 19.5)
                ctx.lineTo(19, 15.5)
                ctx.stroke()
            } else if (n === "lock") {
                ctx.beginPath()
                ctx.roundedRect(5.5, 10.5, 13, 9.5, 2.5, 2.5)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(12, 8.8, 3.3, Math.PI, 0, false)
                ctx.stroke()
            } else {
                // Default prism diamond
                ctx.beginPath()
                ctx.moveTo(12, 4)
                ctx.lineTo(19.5, 12)
                ctx.lineTo(12, 20)
                ctx.lineTo(4.5, 12)
                ctx.closePath()
                ctx.stroke()
            }
            ctx.restore()
        }
    }
}
