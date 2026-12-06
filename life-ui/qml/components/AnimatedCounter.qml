import QtQuick
import Reverb.Life

Text {
    id: counter

    property real targetValue: 0
    property int decimals: 0
    property string prefix: ""
    property string suffix: ""
    property bool compactFormat: false

    property real _displayValue: 0

    onTargetValueChanged: {
        if (Motion.reduced) {
            _displayValue = targetValue
        } else {
            valAnim.stop()
            valAnim.from = _displayValue
            valAnim.to = targetValue
            valAnim.start()
        }
    }

    Component.onCompleted: {
        if (Motion.reduced) {
            _displayValue = targetValue
        } else {
            valAnim.from = 0
            valAnim.to = targetValue
            valAnim.start()
        }
    }

    NumberAnimation {
        id: valAnim
        target: counter
        property: "_displayValue"
        duration: Motion.emphasis
        easing.type: Motion.easeQuint
    }

    function formatNum(v) {
        if (compactFormat) {
            if (Math.abs(v) >= 1000000) return (v / 1000000).toFixed(2) + "M"
            if (Math.abs(v) >= 10000) return (v / 1000).toFixed(1) + "K"
        }
        var fixed = v.toFixed(decimals)
        var parts = fixed.split(".")
        parts[0] = parts[0].replace(/\B(?=(\d{3})+(?!\d))/g, ",")
        return parts.join(".")
    }

    text: prefix + formatNum(_displayValue) + suffix
    color: LiquidTheme.textPrimary
    font.family: LiquidTheme.displayFont
    font.weight: Font.DemiBold
}
