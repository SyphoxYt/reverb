import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Reverb.Life

Item {
    id: levelsView

    property int selectedIndex: -1
    property var selectedLevel: null

    function openDetail(itemData) {
        selectedLevel = itemData
        detailDrawer.visible = true
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 14

        // Filter & Sort Toolbar
        GlassSurface {
            Layout.fillWidth: true
            implicitHeight: toolbarFlow.implicitHeight + 20
            radius: LiquidTheme.radiusCard
            elevation: 1

            Flow {
                id: toolbarFlow
                anchors.fill: parent
                anchors.margins: 10
                spacing: 8

                // Glass Search Input
                GlassSurface {
                    width: Math.min(240, Math.max(170, levelsView.width * 0.28))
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
                            id: searchField
                            Layout.fillWidth: true
                            color: LiquidTheme.textPrimary
                            selectionColor: LiquidTheme.accentCyan
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 13
                            clip: true
                            onTextChanged: LifeBackend.levelsModel.searchText = text

                            Text {
                                visible: searchField.text.length === 0
                                text: "Search levels or creators..."
                                color: LiquidTheme.textMuted
                                font.family: LiquidTheme.bodyFont
                                font.pixelSize: 12
                                anchors.verticalCenter: parent.verticalCenter
                            }
                        }
                    }
                }

                // Sort Pills
                Row {
                    spacing: 4
                    height: 34
                    Repeater {
                        model: [
                            { label: "Most Time", mode: 0 },
                            { label: "Attempts", mode: 1 },
                            { label: "Deaths", mode: 2 },
                            { label: "Sessions", mode: 3 },
                            { label: "Best %", mode: 4 },
                            { label: "Recent", mode: 5 }
                        ]
                        LiquidButton {
                            compact: true
                            height: 34
                            text: modelData.label
                            active: LifeBackend.levelsModel.sortMode === modelData.mode
                            onClicked: LifeBackend.levelsModel.sortMode = modelData.mode
                        }
                    }
                }

                // Top Limit Pills
                Row {
                    spacing: 4
                    height: 34
                    Repeater {
                        model: [
                            { label: "All", val: 0 },
                            { label: "Top 10", val: 10 },
                            { label: "Top 25", val: 25 }
                        ]
                        LiquidButton {
                            compact: true
                            height: 34
                            text: modelData.label
                            active: LifeBackend.levelsModel.limitCount === modelData.val
                            onClicked: LifeBackend.levelsModel.limitCount = modelData.val
                        }
                    }
                }

                LiquidButton {
                    compact: true
                    height: 34
                    text: "Completed"
                    active: LifeBackend.levelsModel.onlyCompleted
                    onClicked: LifeBackend.levelsModel.onlyCompleted = !LifeBackend.levelsModel.onlyCompleted
                }

                LiquidButton {
                    compact: true
                    height: 34
                    text: "Demons"
                    active: LifeBackend.levelsModel.onlyDemons
                    onClicked: LifeBackend.levelsModel.onlyDemons = !LifeBackend.levelsModel.onlyDemons
                }
            }
        }

        // Main Split: Levels List + Optional Slide-In Level Inspector Panel
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 14

            ListView {
                id: list
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                spacing: 8
                model: LifeBackend.levelsModel
                boundsBehavior: Flickable.StopAtBounds

                delegate: Item {
                    id: rowWrapper
                    readonly property bool withinLimit: LifeBackend.levelsModel.limitCount === 0 || index < LifeBackend.levelsModel.limitCount
                    width: list.width
                    visible: withinLimit
                    height: withinLimit ? 74 : 0

                    GlassSurface {
                        anchors.fill: parent
                        radius: LiquidTheme.radiusCard
                        elevation: 1
                        interactive: true
                        accentGlow: model.completed
                            ? Qt.rgba(0.28, 0.87, 0.55, 0.08)
                            : Qt.rgba(0, 0, 0, 0)

                        onClicked: levelsView.openDetail({
                            levelKey: model.levelKey,
                            levelId: model.levelId,
                            name: model.name,
                            creator: model.creator,
                            difficulty: model.difficulty,
                            isDemon: model.isDemon,
                            isPlatformer: model.isPlatformer,
                            firstPlayed: model.firstPlayed,
                            lastPlayed: model.lastPlayed,
                            playtimeSec: model.playtimeSec,
                            normalPlaytimeSec: model.normalPlaytimeSec,
                            practicePlaytimeSec: model.practicePlaytimeSec,
                            attempts: model.attempts,
                            normalAttempts: model.normalAttempts,
                            practiceAttempts: model.practiceAttempts,
                            deaths: model.deaths,
                            sessions: model.sessions,
                            bestNormalPct: model.bestNormalPct,
                            bestPracticePct: model.bestPracticePct,
                            completed: model.completed
                        })

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 16
                            anchors.rightMargin: 16
                            spacing: 14

                            // Difficulty & Completion Color Pill
                            Rectangle {
                                width: 6
                                height: 38
                                radius: 3
                                color: LiquidTheme.difficultyColor(model.difficulty, model.isDemon)
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 3

                                RowLayout {
                                    spacing: 8
                                    Text {
                                        text: model.name
                                        color: LiquidTheme.textPrimary
                                        font.family: LiquidTheme.displayFont
                                        font.pixelSize: 15
                                        font.weight: Font.DemiBold
                                        elide: Text.ElideRight
                                    }

                                    Rectangle {
                                        radius: LiquidTheme.radiusPill
                                        color: Qt.rgba(LiquidTheme.difficultyColor(model.difficulty, model.isDemon).r,
                                                       LiquidTheme.difficultyColor(model.difficulty, model.isDemon).g,
                                                       LiquidTheme.difficultyColor(model.difficulty, model.isDemon).b, 0.16)
                                        border.width: 1
                                        border.color: Qt.rgba(LiquidTheme.difficultyColor(model.difficulty, model.isDemon).r,
                                                              LiquidTheme.difficultyColor(model.difficulty, model.isDemon).g,
                                                              LiquidTheme.difficultyColor(model.difficulty, model.isDemon).b, 0.45)
                                        implicitWidth: diffLbl.implicitWidth + 14
                                        implicitHeight: 20

                                        Text {
                                            id: diffLbl
                                            anchors.centerIn: parent
                                            text: model.difficulty
                                            color: LiquidTheme.difficultyColor(model.difficulty, model.isDemon)
                                            font.family: LiquidTheme.bodyFont
                                            font.pixelSize: 10
                                            font.weight: Font.Bold
                                        }
                                    }

                                    Rectangle {
                                        visible: model.completed
                                        radius: LiquidTheme.radiusPill
                                        color: Qt.rgba(0.28, 0.87, 0.55, 0.16)
                                        border.width: 1
                                        border.color: LiquidTheme.accentEmerald
                                        implicitWidth: 66
                                        implicitHeight: 20
                                        Text {
                                            anchors.centerIn: parent
                                            text: "CLEARED"
                                            color: LiquidTheme.accentEmerald
                                            font.family: LiquidTheme.bodyFont
                                            font.pixelSize: 9
                                            font.weight: Font.Bold
                                        }
                                    }
                                }

                                Text {
                                    text: "by " + model.creator + "  ·  " + model.sessions + " sessions  ·  " + model.attempts + " attempts  ·  " + model.deaths + " deaths"
                                    color: LiquidTheme.textMuted
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 12
                                    elide: Text.ElideRight
                                    Layout.fillWidth: true
                                }
                            }

                            ColumnLayout {
                                Layout.alignment: Qt.AlignVCenter
                                spacing: 2

                                Text {
                                    Layout.alignment: Qt.AlignRight
                                    text: LifeBackend.formatDuration(model.playtimeSec)
                                    color: LiquidTheme.textPrimary
                                    font.family: LiquidTheme.displayFont
                                    font.pixelSize: 15
                                    font.weight: Font.Bold
                                }

                                Text {
                                    Layout.alignment: Qt.AlignRight
                                    text: "PB " + Math.round(model.bestNormalPct) + "%"
                                    color: model.completed ? LiquidTheme.accentEmerald : LiquidTheme.accentCyan
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                }
                            }
                        }
                    }
                }

                // Empty State
                GlassSurface {
                    visible: list.count === 0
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
                            name: "levels"
                            size: 28
                            color: LiquidTheme.textMuted
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "No Levels Match Filter"
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 15
                            font.weight: Font.DemiBold
                        }
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "Enter any level in Geometry Dash to track it automatically."
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 12
                        }
                    }
                }
            }

            // Side Level Inspector Panel (pure QML glass panel, no dropdowns)
            GlassSurface {
                id: detailDrawer
                visible: false
                Layout.preferredWidth: 336
                Layout.fillHeight: true
                radius: LiquidTheme.radiusHero
                elevation: 2

                Flickable {
                    anchors.fill: parent
                    anchors.margins: 16
                    contentWidth: width
                    contentHeight: inspectorCol.implicitHeight + 16
                    clip: true

                    ColumnLayout {
                        id: inspectorCol
                        width: parent.width
                        spacing: 12

                        RowLayout {
                            Layout.fillWidth: true
                            ColumnLayout {
                                Layout.fillWidth: true
                                spacing: 2
                                Text {
                                    Layout.fillWidth: true
                                    text: levelsView.selectedLevel ? levelsView.selectedLevel.name : ""
                                    color: LiquidTheme.textPrimary
                                    font.family: LiquidTheme.displayFont
                                    font.pixelSize: 18
                                    font.weight: Font.Bold
                                    elide: Text.ElideRight
                                }
                                Text {
                                    text: levelsView.selectedLevel ? ("by " + levelsView.selectedLevel.creator + " · ID " + levelsView.selectedLevel.levelId) : ""
                                    color: LiquidTheme.textSecondary
                                    font.family: LiquidTheme.bodyFont
                                    font.pixelSize: 12
                                }
                            }
                            LiquidButton {
                                compact: true
                                iconName: "close"
                                onClicked: detailDrawer.visible = false
                            }
                        }

                        // Normal vs Practice Playtime split bar
                        GlassSurface {
                            Layout.fillWidth: true
                            height: 68
                            radius: 14
                            elevation: 0

                            ColumnLayout {
                                anchors.fill: parent
                                anchors.margins: 12
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    Text {
                                        text: "Normal: " + (levelsView.selectedLevel ? LifeBackend.formatDuration(levelsView.selectedLevel.normalPlaytimeSec) : "0s")
                                        color: LiquidTheme.accentCyan
                                        font.family: LiquidTheme.bodyFont
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                    }
                                    Item { Layout.fillWidth: true }
                                    Text {
                                        text: "Practice: " + (levelsView.selectedLevel ? LifeBackend.formatDuration(levelsView.selectedLevel.practicePlaytimeSec) : "0s")
                                        color: LiquidTheme.accentViolet
                                        font.family: LiquidTheme.bodyFont
                                        font.pixelSize: 11
                                        font.weight: Font.DemiBold
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 6
                                    radius: 3
                                    color: LiquidTheme.accentViolet

                                    Rectangle {
                                        height: parent.height
                                        width: {
                                            if (!levelsView.selectedLevel || levelsView.selectedLevel.playtimeSec <= 0) return parent.width
                                            return parent.width * (levelsView.selectedLevel.normalPlaytimeSec / levelsView.selectedLevel.playtimeSec)
                                        }
                                        radius: 3
                                        color: LiquidTheme.accentCyan
                                    }
                                }
                            }
                        }

                        // Key Metrics
                        GridLayout {
                            Layout.fillWidth: true
                            columns: 2
                            columnSpacing: 8
                            rowSpacing: 8

                            Repeater {
                                model: levelsView.selectedLevel ? [
                                    { k: "Best Normal", v: Math.round(levelsView.selectedLevel.bestNormalPct) + "%" },
                                    { k: "Best Practice", v: Math.round(levelsView.selectedLevel.bestPracticePct) + "%" },
                                    { k: "Total Attempts", v: levelsView.selectedLevel.attempts + " (" + levelsView.selectedLevel.normalAttempts + "N / " + levelsView.selectedLevel.practiceAttempts + "P)" },
                                    { k: "Total Deaths", v: String(levelsView.selectedLevel.deaths) },
                                    { k: "First Played", v: LifeBackend.formatDate(levelsView.selectedLevel.firstPlayed) },
                                    { k: "Last Played", v: LifeBackend.formatDate(levelsView.selectedLevel.lastPlayed) }
                                ] : []

                                GlassSurface {
                                    Layout.fillWidth: true
                                    implicitHeight: 54
                                    radius: 12
                                    elevation: 0
                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 10
                                        spacing: 2
                                        Text {
                                            text: modelData.k
                                            color: LiquidTheme.textMuted
                                            font.family: LiquidTheme.bodyFont
                                            font.pixelSize: 10
                                        }
                                        Text {
                                            Layout.fillWidth: true
                                            text: modelData.v
                                            color: LiquidTheme.textPrimary
                                            font.family: LiquidTheme.bodyFont
                                            font.pixelSize: 12
                                            font.weight: Font.DemiBold
                                            elide: Text.ElideRight
                                        }
                                    }
                                }
                            }
                        }

                        Text {
                            text: "TAG DIFFICULTY / DEMON TIER"
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 10
                            font.weight: Font.Bold
                            font.letterSpacing: 0.9
                        }

                        // Pill selector grid (no dropdown!)
                        Flow {
                            Layout.fillWidth: true
                            spacing: 6

                            Repeater {
                                model: [
                                    { name: "Auto", rank: 1, demon: false },
                                    { name: "Easy", rank: 2, demon: false },
                                    { name: "Normal", rank: 3, demon: false },
                                    { name: "Hard", rank: 4, demon: false },
                                    { name: "Harder", rank: 5, demon: false },
                                    { name: "Insane", rank: 6, demon: false },
                                    { name: "Easy Demon", rank: 7, demon: true },
                                    { name: "Medium Demon", rank: 8, demon: true },
                                    { name: "Hard Demon", rank: 9, demon: true },
                                    { name: "Insane Demon", rank: 10, demon: true },
                                    { name: "Extreme Demon", rank: 11, demon: true }
                                ]

                                LiquidButton {
                                    compact: true
                                    text: modelData.name
                                    active: levelsView.selectedLevel && levelsView.selectedLevel.difficulty === modelData.name
                                    onClicked: {
                                        if (levelsView.selectedLevel) {
                                            LifeBackend.setLevelManualDifficulty(
                                                levelsView.selectedLevel.levelKey,
                                                modelData.name,
                                                modelData.rank,
                                                modelData.demon
                                            )
                                            var updated = Object.assign({}, levelsView.selectedLevel)
                                            updated.difficulty = modelData.name
                                            updated.isDemon = modelData.demon
                                            levelsView.selectedLevel = updated
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
