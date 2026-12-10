import QtQuick
import Reverb.Life

Item {
    id: art

    property string artType: "prism_focus"
    property string rarity: "Common"
    property bool unlocked: true
    property bool interactiveSpin: false
    property real size: 68

    implicitWidth: size
    implicitHeight: size

    property real auraPhase: 0.0

    NumberAnimation on auraPhase {
        running: LifeBackend.panelVisible && art.visible && art.unlocked && !Motion.reduced && (art.rarity === "Legendary" || art.rarity === "Mythic" || art.rarity === "Secret" || art.rarity === "Epic")
        from: 0.0
        to: Math.PI * 2
        duration: (art.rarity === "Mythic" || art.rarity === "Secret") ? 4600 : 7800
        // One shimmer pass when shown. Endless canvas repaints on every rare
        // badge kept the whole dashboard re-rendering at full frame rate.
        loops: 1
    }

    onAuraPhaseChanged: if (unlocked) canvas.requestPaint()
    onArtTypeChanged: canvas.requestPaint()
    onRarityChanged: canvas.requestPaint()
    onUnlockedChanged: canvas.requestPaint()
    onSizeChanged: canvas.requestPaint()

    // Subtle rarity halo glow behind emblem
    Rectangle {
        visible: art.unlocked && art.rarity !== "Common"
        anchors.centerIn: parent
        width: parent.width * 1.12
        height: width
        radius: width / 2
        opacity: art.rarity === "Mythic" ? 0.34 : (art.rarity === "Legendary" ? 0.28 : 0.18)
        gradient: Gradient {
            GradientStop { position: 0.0; color: LiquidTheme.rarityPrimary(art.rarity) }
            GradientStop { position: 0.65; color: Qt.rgba(0, 0, 0, 0) }
        }
    }

    Canvas {
        id: canvas
        anchors.fill: parent
        antialiasing: true

        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            ctx.clearRect(0, 0, width, height)

            var w = width
            var h = height
            var s = Math.min(w, h) / 64.0
            ctx.save()
            ctx.scale(s, s)

            var primary = art.unlocked ? LiquidTheme.rarityPrimary(art.rarity).toString() : "#4A566B"
            var secondary = art.unlocked ? LiquidTheme.raritySecondary(art.rarity).toString() : "#2D3648"
            var ink = art.unlocked ? "#F8FAFC" : "#76849B"

            // Outer faceted crest frame (octagon or hexagon depending on rarity)
            var sides = (art.rarity === "Mythic" || art.rarity === "Legendary" || art.rarity === "Secret") ? 8 : 6
            var cx = 32, cy = 32, rad = 28
            ctx.beginPath()
            for (var i = 0; i < sides; i++) {
                var ang = -Math.PI / 2 + (i * Math.PI * 2) / sides
                var px = cx + rad * Math.cos(ang)
                var py = cy + rad * Math.sin(ang)
                if (i === 0) ctx.moveTo(px, py)
                else ctx.lineTo(px, py)
            }
            ctx.closePath()

            var bgGrad = ctx.createLinearGradient(8, 6, 56, 58)
            bgGrad.addColorStop(0.0, art.unlocked ? Qt.rgba(0.14, 0.19, 0.29, 0.92).toString() : "rgba(22,27,38,0.68)")
            bgGrad.addColorStop(1.0, art.unlocked ? Qt.rgba(0.06, 0.09, 0.15, 0.95).toString() : "rgba(14,18,26,0.75)")
            ctx.fillStyle = bgGrad
            ctx.fill()

            var rimGrad = ctx.createLinearGradient(6, 6, 58, 58)
            rimGrad.addColorStop(0.0, primary)
            rimGrad.addColorStop(0.5, art.unlocked ? "#FFFFFF" : "#3E4A60")
            rimGrad.addColorStop(1.0, secondary)
            ctx.strokeStyle = rimGrad
            ctx.lineWidth = (art.rarity === "Mythic" || art.rarity === "Secret") ? 2.4 : 1.9
            ctx.stroke()

            // Inner specular chamfer ring
            ctx.beginPath()
            ctx.arc(cx, cy, 20.5, 0, Math.PI * 2)
            ctx.strokeStyle = art.unlocked ? "rgba(255,255,255,0.14)" : "rgba(255,255,255,0.05)"
            ctx.lineWidth = 1
            ctx.stroke()

            // Iridescent moving accent arc for Epic/Legendary/Mythic/Secret
            if (art.unlocked && (art.rarity === "Epic" || art.rarity === "Legendary" || art.rarity === "Mythic" || art.rarity === "Secret")) {
                ctx.beginPath()
                ctx.arc(cx, cy, 23.2, art.auraPhase, art.auraPhase + Math.PI * 0.55)
                ctx.strokeStyle = primary
                ctx.lineWidth = 1.6
                ctx.lineCap = "round"
                ctx.stroke()
            }

            // Custom Center Emblem Artwork
            var embGrad = ctx.createLinearGradient(18, 16, 46, 48)
            embGrad.addColorStop(0.0, ink)
            embGrad.addColorStop(0.55, primary)
            embGrad.addColorStop(1.0, secondary)

            ctx.strokeStyle = embGrad
            ctx.fillStyle = embGrad
            ctx.lineWidth = 2.0
            ctx.lineCap = "round"
            ctx.lineJoin = "round"

            var t = art.artType
            if (t === "hourglass") {
                ctx.beginPath()
                ctx.moveTo(22, 18); ctx.lineTo(42, 18)
                ctx.moveTo(22, 46); ctx.lineTo(42, 46)
                ctx.moveTo(24, 18); ctx.bezierCurveTo(24, 28, 32, 30, 32, 32)
                ctx.bezierCurveTo(32, 34, 40, 36, 40, 46)
                ctx.moveTo(40, 18); ctx.bezierCurveTo(40, 28, 32, 30, 32, 32)
                ctx.bezierCurveTo(32, 34, 24, 36, 24, 46)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(27, 45); ctx.lineTo(37, 45); ctx.lineTo(32, 38); ctx.closePath()
                ctx.fill()
            } else if (t === "chrono_ring") {
                ctx.beginPath()
                ctx.arc(32, 32, 12.5, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(32, 24); ctx.lineTo(32, 32); ctx.lineTo(38, 36)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(32, 32, 16, -0.7, 0.7)
                ctx.arc(32, 32, 16, Math.PI - 0.7, Math.PI + 0.7)
                ctx.stroke()
            } else if (t === "celestial_core") {
                ctx.beginPath()
                ctx.ellipse(32, 32, 16, 6.2, -0.45, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.ellipse(32, 32, 16, 6.2, 0.45, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(32, 32, 5.5, 0, Math.PI * 2)
                ctx.fill()
            } else if (t === "prism_mythic") {
                ctx.beginPath()
                ctx.moveTo(32, 15)
                ctx.lineTo(44, 30)
                ctx.lineTo(32, 49)
                ctx.lineTo(20, 30)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(32, 15); ctx.lineTo(32, 49)
                ctx.moveTo(20, 30); ctx.lineTo(44, 30)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(32, 22); ctx.lineTo(37, 30); ctx.lineTo(32, 39); ctx.lineTo(27, 30); ctx.closePath()
                ctx.fill()
            } else if (t === "obsidian_skull") {
                ctx.beginPath()
                ctx.arc(32, 29, 10, Math.PI * 0.76, Math.PI * 0.24, false)
                ctx.lineTo(37, 39); ctx.lineTo(37, 44); ctx.lineTo(27, 44); ctx.lineTo(27, 39)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(28.5, 30, 1.8, 0, Math.PI * 2)
                ctx.arc(35.5, 30, 1.8, 0, Math.PI * 2)
                ctx.fill()
            } else if (t === "shattered_shard") {
                ctx.beginPath()
                ctx.moveTo(34, 15); ctx.lineTo(42, 26); ctx.lineTo(36, 36); ctx.lineTo(40, 48)
                ctx.lineTo(27, 43); ctx.lineTo(22, 28); ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(34, 15); ctx.lineTo(29, 32); ctx.lineTo(36, 36)
                ctx.stroke()
            } else if (t === "phoenix_crest") {
                ctx.beginPath()
                ctx.moveTo(32, 16)
                ctx.bezierCurveTo(42, 20, 46, 30, 41, 39)
                ctx.lineTo(32, 47)
                ctx.lineTo(23, 39)
                ctx.bezierCurveTo(18, 30, 22, 20, 32, 16)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(24, 29); ctx.lineTo(32, 23); ctx.lineTo(40, 29)
                ctx.lineTo(32, 41); ctx.closePath()
                ctx.fill()
            } else if (t === "victory_star") {
                ctx.beginPath()
                for (var st = 0; st < 10; st++) {
                    var sr = (st % 2 === 0) ? 14.5 : 6.2
                    var sa = -Math.PI / 2 + st * Math.PI / 5
                    var sx = 32 + sr * Math.cos(sa)
                    var sy = 32 + sr * Math.sin(sa)
                    if (st === 0) ctx.moveTo(sx, sy)
                    else ctx.lineTo(sx, sy)
                }
                ctx.closePath()
                ctx.fill()
            } else if (t === "demon_crown") {
                ctx.beginPath()
                ctx.moveTo(19, 38)
                ctx.lineTo(21, 22)
                ctx.lineTo(27, 30)
                ctx.lineTo(32, 18)
                ctx.lineTo(37, 30)
                ctx.lineTo(43, 22)
                ctx.lineTo(45, 38)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(21, 43); ctx.lineTo(43, 43)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(32, 31, 2.4, 0, Math.PI * 2)
                ctx.fill()
            } else if (t === "endurance_shield") {
                ctx.beginPath()
                ctx.moveTo(32, 17)
                ctx.lineTo(44, 22)
                ctx.quadraticCurveTo(44, 38, 32, 47)
                ctx.quadraticCurveTo(20, 38, 20, 22)
                ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(27, 31); ctx.lineTo(31, 35); ctx.lineTo(38, 26)
                ctx.stroke()
            } else if (t === "crescent_moon") {
                ctx.beginPath()
                ctx.arc(33, 32, 12.5, 0.55, Math.PI * 2 - 0.55, false)
                ctx.bezierCurveTo(28, 37, 28, 27, 38, 21.5)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(41, 24, 2.0, 0, Math.PI * 2)
                ctx.fill()
            } else if (t === "flame_crest") {
                ctx.beginPath()
                ctx.moveTo(32, 16)
                ctx.bezierCurveTo(41, 23, 44, 31, 41, 39)
                ctx.bezierCurveTo(39, 44, 36, 46, 32, 46)
                ctx.bezierCurveTo(28, 46, 25, 44, 23, 39)
                ctx.bezierCurveTo(20, 32, 25, 26, 28, 23)
                ctx.bezierCurveTo(28, 27, 31, 28, 32, 28)
                ctx.bezierCurveTo(34, 24, 33, 19, 32, 16)
                ctx.stroke()
            } else if (t === "infinity_loop") {
                ctx.beginPath()
                ctx.moveTo(32, 32)
                ctx.bezierCurveTo(25, 22, 17, 26, 19, 34)
                ctx.bezierCurveTo(21, 41, 28, 39, 32, 32)
                ctx.bezierCurveTo(36, 25, 43, 23, 45, 30)
                ctx.bezierCurveTo(47, 38, 39, 42, 32, 32)
                ctx.stroke()
            } else if (t === "compass_prism") {
                ctx.beginPath()
                ctx.arc(32, 32, 13.5, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.moveTo(32, 21); ctx.lineTo(36, 32); ctx.lineTo(32, 43); ctx.lineTo(28, 32); ctx.closePath()
                ctx.fill()
            } else if (t === "void_reverb") {
                ctx.beginPath()
                ctx.arc(32, 32, 13.5, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.ellipse(32, 32, 17, 5.2, -0.5, 0, Math.PI * 2)
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(34, 31, 6.2, 0, Math.PI * 2)
                ctx.fill()
            } else {
                // prism_focus default
                ctx.beginPath()
                ctx.moveTo(32, 17); ctx.lineTo(45, 38); ctx.lineTo(19, 38); ctx.closePath()
                ctx.stroke()
                ctx.beginPath()
                ctx.arc(32, 32, 3.2, 0, Math.PI * 2)
                ctx.fill()
            }

            // Glass glaze overlay over top half of medallion
            var sheen = ctx.createLinearGradient(0, 6, 0, 34)
            sheen.addColorStop(0.0, "rgba(255,255,255,0.18)")
            sheen.addColorStop(1.0, "rgba(255,255,255,0.0)")
            ctx.fillStyle = sheen
            ctx.beginPath()
            ctx.arc(32, 32, 24, Math.PI, 0, false)
            ctx.closePath()
            ctx.fill()

            ctx.restore()
        }
    }
}
