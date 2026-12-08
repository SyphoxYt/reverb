import QtQuick
import Reverb.Life

Item {
    id: root

    property real radius: LiquidTheme.radiusCard
    property int elevation: 1 // 0=subtle, 1=card, 2=elevated hero, 3=floating modal
    property color tintColor: elevation === 2
        ? LiquidTheme.glassElevatedFill
        : (elevation === 0 ? Qt.rgba(0.08, 0.11, 0.18, 0.34) : LiquidTheme.glassFill)
    property color hoverColor: LiquidTheme.glassHoverFill
    property color accentGlow: Qt.rgba(0.35, 0.89, 0.93, 0.0)
    property bool interactive: false
    property bool hovered: interactiveArea.containsMouse
    property bool pressed: interactiveArea.pressed
    property int enterIndex: -1
    default property alias content: bodyContainer.data

    signal clicked()

    property real _enterProgress: 1.0

    opacity: _enterProgress
    transform: [
        Scale {
            origin.x: root.width / 2
            origin.y: root.height / 2
            xScale: root.interactive ? Motion.scaleForPress(root.pressed, root.hovered) : 1.0
            yScale: root.interactive ? Motion.scaleForPress(root.pressed, root.hovered) : 1.0
            Behavior on xScale { NumberAnimation { duration: Motion.micro; easing.type: Motion.easeOut } }
            Behavior on yScale { NumberAnimation { duration: Motion.micro; easing.type: Motion.easeOut } }
        }
    ]

    // Outer ambient shadow layer
    Rectangle {
        anchors.fill: parent
        anchors.topMargin: elevation >= 2 ? 6 : 3
        anchors.leftMargin: -1
        anchors.rightMargin: -1
        anchors.bottomMargin: elevation >= 2 ? -6 : -3
        radius: root.radius + 2
        color: Qt.rgba(0, 0, 0, LiquidTheme.isArctic ? (elevation >= 2 ? 0.14 : 0.08) : (elevation >= 2 ? 0.34 : 0.22))
    }

    // Base frosted glass body
    Rectangle {
        id: glassBody
        anchors.fill: parent
        radius: root.radius
        clip: true
        color: root.interactive && root.hovered ? root.hoverColor : root.tintColor

        Behavior on color {
            ColorAnimation { duration: Motion.micro; easing.type: Motion.easeOut }
        }

        // Top specular liquid reflection sheen
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: Math.min(parent.height * 0.52, 92)
            radius: root.radius
            gradient: Gradient {
                GradientStop { position: 0.0; color: root.hovered ? Qt.rgba(1, 1, 1, 0.16) : LiquidTheme.innerSheenTop }
                GradientStop { position: 0.55; color: LiquidTheme.innerSheenMid }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        // Optional accent aurora wash inside card
        Rectangle {
            anchors.fill: parent
            radius: root.radius
            visible: root.accentGlow.a > 0.01
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: root.accentGlow }
                GradientStop { position: 0.65; color: "transparent" }
            }
        }

        // Interactive cursor caustic highlight
        Rectangle {
            id: cursorOrb
            visible: root.interactive && root.hovered && !Motion.reduced
            width: Math.max(180, parent.width * 0.55)
            height: width
            radius: width / 2
            x: (interactiveArea.mouseX || parent.width / 2) - width / 2
            y: (interactiveArea.mouseY || parent.height / 2) - height / 2
            opacity: root.hovered ? 0.85 : 0.0
            gradient: Gradient {
                GradientStop { position: 0.0; color: LiquidTheme.hoverCaustic }
                GradientStop { position: 0.55; color: Qt.rgba(0.45, 0.82, 1.0, 0.03) }
                GradientStop { position: 1.0; color: "transparent" }
            }
            Behavior on opacity { NumberAnimation { duration: Motion.fast } }
        }

        // Bottom inner refraction edge
        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.leftMargin: root.radius * 0.5
            anchors.rightMargin: root.radius * 0.5
            height: 1
            color: Qt.rgba(1, 1, 1, 0.08)
        }
    }

    // GPU-accelerated specular beveled outer glass border
    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: "transparent"
        border.width: root.hovered ? 1.3 : 1.0
        border.color: root.hovered ? LiquidTheme.borderBright : LiquidTheme.borderSoft

        Behavior on border.color {
            ColorAnimation { duration: Motion.micro; easing.type: Motion.easeOut }
        }
    }

    Item {
        id: bodyContainer
        anchors.fill: parent
    }

    MouseArea {
        id: interactiveArea
        anchors.fill: parent
        enabled: root.interactive
        hoverEnabled: root.interactive
        acceptedButtons: Qt.LeftButton
        cursorShape: root.interactive ? Qt.PointingHandCursor : Qt.ArrowCursor
        onClicked: root.clicked()
        z: 10
    }
}
