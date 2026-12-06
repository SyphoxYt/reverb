import QtQuick
import QtQuick.Layouts
import Reverb.Life

Flickable {
    id: recordsView
    contentWidth: width
    contentHeight: col.implicitHeight + 36
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    property var records: []

    function refresh() {
        records = LifeBackend.getRecordsList()
    }

    Component.onCompleted: refresh()
    Connections {
        target: LifeBackend
        function onDataUpdated() { recordsView.refresh() }
    }

    ColumnLayout {
        id: col
        width: recordsView.width - 8
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 16

        // Difficulty Crown Banner
        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: LiquidTheme.gapGrid
            rowSpacing: LiquidTheme.gapGrid

            GlassSurface {
                Layout.fillWidth: true
                implicitHeight: 116
                radius: LiquidTheme.radiusHero
                elevation: 2
                enterIndex: 0
                accentGlow: Qt.rgba(0.30, 0.87, 0.55, 0.14)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 4
                    Text {
                        text: "HARDEST DEMON COMPLETED"
                        color: LiquidTheme.accentEmerald
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 11
                        font.weight: Font.Bold
                        font.letterSpacing: 1.1
                    }
                    Text {
                        Layout.fillWidth: true
                        text: LifeBackend.hardestDemonCompleted
                        color: LiquidTheme.textPrimary
                        font.family: LiquidTheme.displayFont
                        font.pixelSize: 20
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: "Hardest Demon Attempted: " + LifeBackend.hardestDemonAttempted
                        color: LiquidTheme.textSecondary
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                }
            }

            GlassSurface {
                Layout.fillWidth: true
                implicitHeight: 116
                radius: LiquidTheme.radiusHero
                elevation: 2
                enterIndex: 1
                accentGlow: Qt.rgba(0.97, 0.76, 0.28, 0.14)

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 18
                    spacing: 4
                    Text {
                        text: "HARDEST LEVEL COMPLETED"
                        color: LiquidTheme.accentAmber
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 11
                        font.weight: Font.Bold
                        font.letterSpacing: 1.1
                    }
                    Text {
                        Layout.fillWidth: true
                        text: LifeBackend.hardestLevelCompleted
                        color: LiquidTheme.textPrimary
                        font.family: LiquidTheme.displayFont
                        font.pixelSize: 20
                        font.weight: Font.Bold
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: "Hardest Attempted: " + LifeBackend.hardestLevelAttempted
                        color: LiquidTheme.textSecondary
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 12
                        elide: Text.ElideRight
                    }
                }
            }
        }

        Text {
            text: "All-Time Personal Records"
            color: LiquidTheme.textPrimary
            font.family: LiquidTheme.displayFont
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }

        GridLayout {
            Layout.fillWidth: true
            columns: recordsView.width >= 780 ? 2 : 1
            columnSpacing: LiquidTheme.gapGrid
            rowSpacing: LiquidTheme.gapGrid

            Repeater {
                model: recordsView.records

                GlassSurface {
                    Layout.fillWidth: true
                    implicitHeight: 96
                    radius: LiquidTheme.radiusCard
                    elevation: 1
                    interactive: true
                    enterIndex: index

                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 16
                        spacing: 14

                        Rectangle {
                            width: 42
                            height: 42
                            radius: 12
                            color: Qt.rgba(0.35, 0.89, 0.93, 0.12)
                            border.width: 1
                            border.color: Qt.rgba(0.35, 0.89, 0.93, 0.30)

                            LiquidIcon {
                                anchors.centerIn: parent
                                name: "records"
                                size: 18
                                color: LiquidTheme.accentCyan
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 2
                            Text {
                                text: modelData.title.toUpperCase()
                                color: LiquidTheme.textMuted
                                font.family: LiquidTheme.bodyFont
                                font.pixelSize: 10
                                font.weight: Font.Bold
                                font.letterSpacing: 0.8
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.value
                                color: LiquidTheme.textPrimary
                                font.family: LiquidTheme.displayFont
                                font.pixelSize: 20
                                font.weight: Font.Bold
                                elide: Text.ElideRight
                            }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.detail
                                color: LiquidTheme.textSecondary
                                font.family: LiquidTheme.bodyFont
                                font.pixelSize: 12
                                elide: Text.ElideRight
                            }
                        }
                    }
                }
            }
        }
    }
}
