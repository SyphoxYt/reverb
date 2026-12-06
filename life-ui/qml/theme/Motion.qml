pragma Singleton
import QtQuick
import Reverb.Life

QtObject {
    id: motion

    readonly property bool reducedFlag: typeof LifeBackend !== "undefined" ? LifeBackend.reducedMotion : false
    readonly property real intensity: typeof LifeBackend !== "undefined" ? LifeBackend.animationIntensity : 1.0
    readonly property bool reduced: reducedFlag || intensity <= 0.05 || LiquidTheme.isMinimal

    function scaledMs(baseMs) {
        if (reduced) return 1
        var mult = Math.max(0.55, Math.min(1.45, intensity))
        return Math.max(16, Math.round(baseMs * mult))
    }

    readonly property int micro: scaledMs(125)
    readonly property int fast: scaledMs(195)
    readonly property int standard: scaledMs(290)
    readonly property int emphasis: scaledMs(430)
    readonly property int chartGrow: scaledMs(500)

    readonly property int easeOut: Easing.OutCubic
    readonly property int easeQuint: Easing.OutQuint
    readonly property int easeInOut: Easing.InOutCubic
    readonly property int easeSpring: (reduced || intensity < 0.7) ? Easing.OutCubic : Easing.OutBack

    function staggerDelay(index, stepMs) {
        if (reduced) return 0
        var s = stepMs !== undefined ? stepMs : 30
        return Math.min(260, Math.max(0, index) * s)
    }

    function scaleForPress(pressed, hovered) {
        if (reduced) return 1.0
        var delta = Math.min(1.3, intensity)
        if (pressed) return 1.0 - (0.026 * delta)
        if (hovered) return 1.0 + (0.012 * delta)
        return 1.0
    }
}
