import QtQuick
import QtQuick.Layouts
import Reverb.Life

Item {
    id: sidebar
    property int currentIndex: 0
    property var items: [
        { title: "Overview", icon: "overview" },
        { title: "Levels",   icon: "levels"   },
        { title: "Activity", icon: "activity" },
        { title: "Insights", icon: "insights" },
        { title: "Records",  icon: "records"  },
        { title: "Vault",    icon: "badges"   },
        { title: "History",  icon: "history"  },
        { title: "Settings", icon: "settings" }
    ]

    signal sectionSelected(int index)
    signal dragDelta(real dx, real dy)

    implicitWidth: 214

    GlassSurface {
        anchors.fill: parent
        radius: LiquidTheme.radiusHero
        elevation: 1
        tintColor: LiquidTheme.sidebarFill

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 14
            spacing: 12

            // Brand / Draggable Header inside sidebar
            Item {
                Layout.fillWidth: true
                height: 52

                MouseArea {
                    id: dragArea
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton
                    cursorShape: Qt.SizeAllCursor
                    property real lastX: 0
                    property real lastY: 0
                    onPressed: function(m) {
                        var pt = mapToItem(null, m.x, m.y)
                        lastX = pt.x
                        lastY = pt.y
                    }
                    onPositionChanged: function(m) {
                        if (!pressed) return
                        var pt = mapToItem(null, m.x, m.y)
                        sidebar.dragDelta(pt.x - lastX, pt.y - lastY)
                        lastX = pt.x
                        lastY = pt.y
                    }
                }

                RowLayout {
                    anchors.fill: parent
                    spacing: 10

                    Rectangle {
                        id: logoBadge
                        width: 38
                        height: 38
                        radius: Math.max(9, LiquidTheme.radiusControl)
                        clip: true
                        color: logoHover.containsMouse ? LiquidTheme.glassHoverFill : LiquidTheme.glassElevatedFill
                        border.width: logoHover.containsMouse ? 1.5 : 1.2
                        border.color: logoHover.containsMouse ? LiquidTheme.accentCyan : LiquidTheme.borderBright
                        scale: logoHover.containsMouse ? 1.12 : 1.0
                        rotation: logoHover.containsMouse ? 6.0 : 0.0

                        Behavior on scale { NumberAnimation { duration: Motion.fast; easing.type: Easing.OutBack } }
                        Behavior on rotation { NumberAnimation { duration: Motion.fast; easing.type: Easing.OutBack } }
                        Behavior on border.color { ColorAnimation { duration: Motion.micro } }
                        Behavior on color { ColorAnimation { duration: Motion.micro } }

                        Image {
                            anchors.fill: parent
                            anchors.margins: 2
                            source: "qrc:/qt/qml/Reverb/Life/qml/assets/reverb-icon.png"
                            fillMode: Image.PreserveAspectFit
                            smooth: true
                            mipmap: true
                        }

                        MouseArea {
                            id: logoHover
                            anchors.fill: parent
                            hoverEnabled: true
                            acceptedButtons: Qt.NoButton
                            cursorShape: Qt.PointingHandCursor
                        }
                    }

                    ColumnLayout {
                        spacing: 1
                        Text {
                            text: "REVERB"
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 13
                            font.weight: Font.Bold
                            font.letterSpacing: 1.0
                        }
                        Text {
                            text: "LIFE  " + ReverbVersion
                            color: LiquidTheme.accentCyan
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                            font.letterSpacing: 0.5
                        }
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                height: 1
                color: LiquidTheme.borderSubtle
            }

            // Navigation stack with smooth sliding liquid indicator pill
            Item {
                id: navListContainer
                Layout.fillWidth: true
                Layout.fillHeight: true

                readonly property real rowHeight: 39
                readonly property real rowGap: 4

                Rectangle {
                    id: activePill
                    width: parent.width
                    height: navListContainer.rowHeight
                    y: sidebar.currentIndex * (navListContainer.rowHeight + navListContainer.rowGap)
                    radius: LiquidTheme.radiusControl + 2
                    gradient: Gradient {
                        orientation: Gradient.Horizontal
                        GradientStop { position: 0.0; color: Qt.rgba(LiquidTheme.accentCyan.r, LiquidTheme.accentCyan.g, LiquidTheme.accentCyan.b, 0.24) }
                        GradientStop { position: 1.0; color: Qt.rgba(LiquidTheme.accentBlue.r, LiquidTheme.accentBlue.g, LiquidTheme.accentBlue.b, 0.12) }
                    }
                    border.width: 1
                    border.color: Qt.rgba(LiquidTheme.accentCyan.r, LiquidTheme.accentCyan.g, LiquidTheme.accentCyan.b, 0.45)

                    Behavior on y {
                        NumberAnimation {
                            duration: Motion.standard
                            easing.type: Motion.easeSpring
                        }
                    }

                    Rectangle {
                        width: 3
                        height: 18
                        radius: 2
                        x: 6
                        anchors.verticalCenter: parent.verticalCenter
                        color: LiquidTheme.accentCyan
                    }
                }

                Column {
                    anchors.fill: parent
                    spacing: navListContainer.rowGap

                    Repeater {
                        model: sidebar.items

                        Item {
                            id: navItem
                            width: navListContainer.width
                            height: navListContainer.rowHeight

                            readonly property bool isCurrent: index === sidebar.currentIndex

                            Rectangle {
                                anchors.fill: parent
                                radius: LiquidTheme.radiusControl + 2
                                color: navMouse.containsMouse && !navItem.isCurrent
                                    ? (LiquidTheme.isArctic ? Qt.rgba(0, 0, 0, 0.05) : Qt.rgba(1, 1, 1, 0.07))
                                    : "transparent"
                                Behavior on color { ColorAnimation { duration: Motion.micro } }
                            }

                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 16
                                anchors.rightMargin: 12
                                spacing: 11

                                LiquidIcon {
                                    name: modelData.icon
                                    size: 16
                                    color: navItem.isCurrent ? LiquidTheme.accentCyan : (navMouse.containsMouse ? LiquidTheme.textPrimary : LiquidTheme.textSecondary)
                                }

                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.title
                                    color: navItem.isCurrent ? LiquidTheme.textPrimary : (navMouse.containsMouse ? LiquidTheme.textPrimary : LiquidTheme.textSecondary)
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 13
                                    font.weight: navItem.isCurrent ? Font.DemiBold : Font.Medium
                                    Behavior on color { ColorAnimation { duration: Motion.micro } }
                                }

                                Rectangle {
                                    visible: modelData.title === "Vault"
                                    radius: 9
                                    color: Qt.rgba(LiquidTheme.accentCyan.r, LiquidTheme.accentCyan.g, LiquidTheme.accentCyan.b, 0.14)
                                    border.width: 1
                                    border.color: Qt.rgba(LiquidTheme.accentCyan.r, LiquidTheme.accentCyan.g, LiquidTheme.accentCyan.b, 0.30)
                                    implicitWidth: vaultCountLbl.implicitWidth + 12
                                    implicitHeight: 18

                                    Text {
                                        id: vaultCountLbl
                                        anchors.centerIn: parent
                                        text: LifeBackend.unlockedBadgesCount + "/" + LifeBackend.totalBadgesCount
                                        color: LiquidTheme.textPrimary
                                        font.family: LiquidTheme.bodyFont
                                        font.pixelSize: 10
                                        font.weight: Font.DemiBold
                                    }
                                }
                            }

                            MouseArea {
                                id: navMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: sidebar.sectionSelected(index)
                            }
                        }
                    }
                }
            }

            // Live In-Game Status Footer
            GlassSurface {
                Layout.fillWidth: true
                height: 48
                radius: LiquidTheme.radiusControl + 2
                elevation: 0

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 9

                    Rectangle {
                        width: 8
                        height: 8
                        radius: 4
                        color: LiquidTheme.accentEmerald

                        SequentialAnimation on opacity {
                            // Endless animations keep Qt's animation timer alive.
                            // Stop it with the panel so gameplay pays nothing.
                            running: LifeBackend.panelVisible && !Motion.reduced
                            // A few pulses on open, then rest: an endless loop
                            // forced a full re-render + frame copy every frame.
                            loops: 3
                            NumberAnimation { from: 1.0; to: 0.35; duration: 1400; easing.type: Easing.InOutSine }
                            NumberAnimation { from: 0.35; to: 1.0; duration: 1400; easing.type: Easing.InOutSine }
                        }
                    }

                    ColumnLayout {
                        spacing: 1
                        Text {
                            text: "In-Game Synced"
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                            font.weight: Font.DemiBold
                        }
                        Text {
                            text: LifeBackend.lastSyncText
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 10
                        }
                    }
                }
            }
        }
    }
}
