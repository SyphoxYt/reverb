import QtQuick
import Reverb.Life

Item {
    id: toggle
    property bool checked: false
    signal toggled(bool checked)

    implicitWidth: 48
    implicitHeight: 28

    scale: ma.pressed && !Motion.reduced ? 0.94 : 1.0
    Behavior on scale { NumberAnimation { duration: Motion.micro; easing.type: Motion.easeOut } }

    Rectangle {
        id: track
        anchors.fill: parent
        radius: height / 2
        color: toggle.checked ? Qt.rgba(0.28, 0.84, 0.65, 0.82) : Qt.rgba(1, 1, 1, 0.14)
        border.width: 1
        border.color: toggle.checked ? Qt.rgba(0.55, 1.0, 0.85, 0.65) : Qt.rgba(1, 1, 1, 0.18)

        Behavior on color { ColorAnimation { duration: Motion.fast; easing.type: Motion.easeOut } }
        Behavior on border.color { ColorAnimation { duration: Motion.fast } }

        // Specular track sheen
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.margins: 2
            height: parent.height * 0.45
            radius: height / 2
            gradient: Gradient {
                GradientStop { position: 0.0; color: Qt.rgba(1, 1, 1, 0.22) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        // Thumb knob
        Rectangle {
            id: knob
            width: ma.pressed ? 24 : 22
            height: 22
            radius: 11
            y: 3
            x: toggle.checked ? parent.width - width - 3 : 3
            color: "#FFFFFF"
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.7)

            Behavior on x { NumberAnimation { duration: Motion.fast; easing.type: Motion.easeSpring } }
            Behavior on width { NumberAnimation { duration: Motion.micro } }
        }
    }

    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: toggle.toggled(!toggle.checked)
    }
}
