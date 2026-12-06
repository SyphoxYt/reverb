import QtQuick
import QtQuick.Layouts
import Reverb.Life

GlassSurface {
    id: previewCard

    property string themeName: ""
    property string subtitle: ""
    property color bgHex: "#090E1A"
    property color surfaceHex: "#162034"
    property color accentHex: "#5AE4EC"
    property color secondaryHex: "#4E9EFF"
    property bool isLight: false
    property bool selected: false

    implicitHeight: 132
    radius: LiquidTheme.radiusCard
    elevation: selected ? 2 : 1
    interactive: true
    accentGlow: selected ? Qt.rgba(accentHex.r, accentHex.g, accentHex.b, 0.20) : Qt.rgba(0, 0, 0, 0)

    // Active selection rim
    Rectangle {
        anchors.fill: parent
        radius: previewCard.radius
        color: "transparent"
        border.width: previewCard.selected ? 2 : 0
        border.color: previewCard.accentHex
        z: 5
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8

        // Miniature Liquid Glass UI Mock Preview
        Rectangle {
            Layout.fillWidth: true
            Layout.fillHeight: true
            radius: Math.max(8, LiquidTheme.radiusControl)
            color: previewCard.bgHex
            clip: true
            border.width: 1
            border.color: previewCard.isLight ? Qt.rgba(0, 0, 0, 0.12) : Qt.rgba(1, 1, 1, 0.16)

            // Ambient orb inside miniature preview
            Rectangle {
                width: 68
                height: 68
                radius: 34
                x: -14
                y: -18
                opacity: 0.42
                gradient: Gradient {
                    GradientStop { position: 0.0; color: previewCard.accentHex }
                    GradientStop { position: 1.0; color: "transparent" }
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.margins: 6
                spacing: 6

                // Mini sidebar
                Rectangle {
                    width: 28
                    Layout.fillHeight: true
                    radius: 6
                    color: previewCard.surfaceHex
                    opacity: 0.90
                    border.width: 1
                    border.color: previewCard.isLight ? Qt.rgba(0, 0, 0, 0.08) : Qt.rgba(1, 1, 1, 0.12)

                    Column {
                        anchors.centerIn: parent
                        spacing: 4
                        Rectangle { width: 16; height: 4; radius: 2; color: previewCard.accentHex }
                        Rectangle { width: 14; height: 3; radius: 1.5; color: previewCard.isLight ? "#64748B" : "#475569" }
                        Rectangle { width: 14; height: 3; radius: 1.5; color: previewCard.isLight ? "#64748B" : "#475569" }
                    }
                }

                // Mini main area
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 4

                    Rectangle {
                        Layout.fillWidth: true
                        height: 22
                        radius: 6
                        color: previewCard.surfaceHex
                        opacity: 0.92
                        RowLayout {
                            anchors.fill: parent
                            anchors.margins: 5
                            Rectangle { width: 26; height: 5; radius: 2.5; color: previewCard.isLight ? "#0F172A" : "#F8FAFC" }
                            Item { Layout.fillWidth: true }
                            Rectangle { width: 14; height: 6; radius: 3; color: previewCard.accentHex }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 4
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 6
                            color: previewCard.surfaceHex
                            opacity: 0.88
                            Row {
                                anchors.bottom: parent.bottom
                                anchors.bottomMargin: 4
                                anchors.horizontalCenter: parent.horizontalCenter
                                spacing: 3
                                Rectangle { width: 5; height: 8; radius: 2; color: previewCard.secondaryHex; anchors.bottom: parent.bottom }
                                Rectangle { width: 5; height: 14; radius: 2; color: previewCard.accentHex; anchors.bottom: parent.bottom }
                                Rectangle { width: 5; height: 11; radius: 2; color: previewCard.secondaryHex; anchors.bottom: parent.bottom }
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: 6
                            color: previewCard.surfaceHex
                            opacity: 0.88
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    text: previewCard.themeName
                    color: LiquidTheme.textPrimary
                    font.family: LiquidTheme.displayFont
                    font.pixelSize: 12
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }
                Text {
                    text: previewCard.subtitle
                    color: LiquidTheme.textMuted
                    font.family: LiquidTheme.bodyFont
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
            }
            Rectangle {
                visible: previewCard.selected
                width: 18
                height: 18
                radius: 9
                color: previewCard.accentHex
                LiquidIcon {
                    anchors.centerIn: parent
                    name: "check"
                    size: 11
                    color: previewCard.isLight ? "#FFFFFF" : "#061018"
                }
            }
        }
    }
}
