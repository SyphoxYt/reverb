import QtQuick
import QtQuick.Layouts
import Reverb.Life

Item {
    id: historyView

    property string searchQuery: ""

    ColumnLayout {
        anchors.fill: parent
        spacing: 14

        GlassSurface {
            Layout.fillWidth: true
            height: 54
            radius: LiquidTheme.radiusCard
            elevation: 1

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 14
                spacing: 12

                ColumnLayout {
                    spacing: 1
                    Text {
                        text: "Play Session Timeline"
                        color: LiquidTheme.textPrimary
                        font.family: LiquidTheme.displayFont
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                    }
                    Text {
                        text: historyList.count + " recorded sessions  ·  Newest first"
                        color: LiquidTheme.textMuted
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 11
                    }
                }

                Item { Layout.fillWidth: true }

                GlassSurface {
                    width: 230
                    height: 34
                    radius: LiquidTheme.radiusPill
                    elevation: 0

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 12
                        anchors.rightMargin: 10
                        spacing: 8
                        LiquidIcon {
                            name: "search"
                            size: 14
                            color: LiquidTheme.textMuted
                        }
                        TextInput {
                            id: histSearch
                            Layout.fillWidth: true
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 12
                            clip: true
                            onTextChanged: historyView.searchQuery = text.trim().toLowerCase()

                            Text {
                                visible: histSearch.text.length === 0
                                text: "Filter by level..."
                                color: LiquidTheme.textMuted
                                font.family: LiquidTheme.bodyFont
                                font.pixelSize: 12
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                }
            }
        }

        ListView {
            id: historyList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 8
            model: LifeBackend.historyModel
            boundsBehavior: Flickable.StopAtBounds

            delegate: Item {
                readonly property bool matches: historyView.searchQuery.length === 0
                    || (model.levelName || "").toLowerCase().indexOf(historyView.searchQuery) !== -1
                width: historyList.width
                visible: matches
                height: matches ? 72 : 0

                GlassSurface {
                    anchors.fill: parent
                    radius: LiquidTheme.radiusCard
                    elevation: 1
                    accentGlow: model.completed ? Qt.rgba(0.28, 0.87, 0.55, 0.08) : Qt.rgba(0, 0, 0, 0)

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 16
                        spacing: 14

                        // Timeline node dot
                        Rectangle {
                            width: 10
                            height: 10
                            radius: 5
                            color: model.completed ? LiquidTheme.accentEmerald : LiquidTheme.accentCyan
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            spacing: 3

                            RowLayout {
                                spacing: 8
                                Text {
                                    text: model.levelName
                                    color: LiquidTheme.textPrimary
                                    font.family: LiquidTheme.displayFont
                                    font.pixelSize: 14
                                    font.weight: Font.DemiBold
                                    elide: Text.ElideRight
                                }
                                Rectangle {
                                    visible: model.completed
                                    radius: LiquidTheme.radiusPill
                                    color: Qt.rgba(0.28, 0.87, 0.55, 0.16)
                                    border.width: 1
                                    border.color: LiquidTheme.accentEmerald
                                    implicitWidth: 68
                                    implicitHeight: 19
                                    Text {
                                        anchors.centerIn: parent
                                        text: "COMPLETED"
                                        color: LiquidTheme.accentEmerald
                                        font.family: LiquidTheme.bodyFont
                                        font.pixelSize: 9
                                        font.weight: Font.Bold
                                    }
                                }
                            }

                            Text {
                                text: LifeBackend.formatDate(model.startTime) + "   ·   "
                                    + model.attempts + " attempts   ·   "
                                    + model.deaths + " deaths"
                                color: LiquidTheme.textMuted
                                font.family: LiquidTheme.bodyFont
                                font.pixelSize: 12
                            }
                        }

                        ColumnLayout {
                            spacing: 2
                            Text {
                                Layout.alignment: Qt.AlignRight
                                text: LifeBackend.formatDuration(model.durationSec)
                                color: LiquidTheme.textPrimary
                                font.family: LiquidTheme.displayFont
                                font.pixelSize: 15
                                font.weight: Font.Bold
                            }
                            Text {
                                Layout.alignment: Qt.AlignRight
                                text: "Peak " + Math.round(model.bestPct) + "%"
                                color: model.completed ? LiquidTheme.accentEmerald : LiquidTheme.accentCyan
                                font.family: LiquidTheme.bodyFont
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                            }
                        }
                    }
                }
            }

            GlassSurface {
                visible: historyList.count === 0
                anchors.centerIn: parent
                width: Math.min(400, parent.width - 40)
                height: 150
                radius: LiquidTheme.radiusHero
                elevation: 1

                ColumnLayout {
                    anchors.centerIn: parent
                    spacing: 8
                    LiquidIcon {
                        Layout.alignment: Qt.AlignHCenter
                        name: "history"
                        size: 28
                        color: LiquidTheme.textMuted
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "No Sessions Logged Yet"
                        color: LiquidTheme.textPrimary
                        font.family: LiquidTheme.displayFont
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: "Play any Geometry Dash level and your runs appear here automatically."
                        color: LiquidTheme.textMuted
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 12
                    }
                }
            }
        }
    }
}
