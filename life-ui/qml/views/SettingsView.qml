import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Reverb.Life

Flickable {
    id: settingsView
    contentWidth: width
    contentHeight: col.implicitHeight + 36
    clip: true
    boundsBehavior: Flickable.StopAtBounds

    property var themesList: []
    property var backupsList: []

    function refreshLists() {
        themesList = LifeBackend.getThemesCatalog()
        backupsList = LifeBackend.getBackupsList()
    }

    Component.onCompleted: refreshLists()
    Connections {
        target: LifeBackend
        function onDataUpdated() { settingsView.refreshLists() }
    }

    ColumnLayout {
        id: col
        width: settingsView.width - 8
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 14

        // Theme Gallery with Live Mini Previews
        GlassSurface {
            Layout.fillWidth: true
            implicitHeight: themeCol.implicitHeight + 36
            radius: LiquidTheme.radiusHero
            elevation: 1

            ColumnLayout {
                id: themeCol
                anchors.fill: parent
                anchors.margins: 18
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        spacing: 1
                        Text {
                            text: "Theme Gallery"
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 16
                            font.weight: Font.Bold
                        }
                        Text {
                            text: "Choose a complete material system — persists automatically across Geometry Dash restarts."
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 12
                        }
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: settingsView.width >= 760 ? 4 : (settingsView.width >= 520 ? 3 : 2)
                    columnSpacing: 10
                    rowSpacing: 10

                    Repeater {
                        model: settingsView.themesList

                        ThemePreviewCard {
                            Layout.fillWidth: true
                            themeName: modelData.name
                            subtitle: modelData.subtitle
                            bgHex: modelData.bgHex
                            surfaceHex: modelData.surfaceHex
                            accentHex: modelData.accentHex
                            secondaryHex: modelData.secondaryHex
                            isLight: modelData.isLight
                            selected: LifeBackend.themeName === modelData.name
                            onClicked: LifeBackend.themeName = modelData.name
                        }
                    }
                }
            }
        }

        // Visual Customization Controls
        GlassSurface {
            Layout.fillWidth: true
            implicitHeight: custCol.implicitHeight + 36
            radius: LiquidTheme.radiusHero
            elevation: 1

            ColumnLayout {
                id: custCol
                anchors.fill: parent
                anchors.margins: 18
                spacing: 14

                Text {
                    text: "Material, Accent & Motion Customization"
                    color: LiquidTheme.textPrimary
                    font.family: LiquidTheme.displayFont
                    font.pixelSize: 16
                    font.weight: Font.Bold
                }

                // Accent Color Swatches
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    Text {
                        text: "Accent Colour"
                        color: LiquidTheme.textPrimary
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 13
                        font.weight: Font.Medium
                    }
                    Item { Layout.fillWidth: true }

                    LiquidButton {
                        compact: true
                        text: "Theme Default"
                        active: LifeBackend.customAccent.length === 0
                        onClicked: LifeBackend.customAccent = ""
                    }

                    Repeater {
                        model: ["#5AE4EC", "#4E9EFF", "#A388FF", "#47DF8C", "#F7C348", "#FF5370", "#FF5EDB"]
                        Rectangle {
                            width: 24
                            height: 24
                            radius: 12
                            color: modelData
                            border.width: LifeBackend.customAccent === modelData ? 2.5 : 1
                            border.color: LifeBackend.customAccent === modelData ? "#FFFFFF" : Qt.rgba(1, 1, 1, 0.30)
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: LifeBackend.customAccent = modelData
                            }
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: LiquidTheme.borderSubtle }

                // Reusable inline sliders grid
                GridLayout {
                    Layout.fillWidth: true
                    columns: settingsView.width >= 720 ? 2 : 1
                    columnSpacing: 18
                    rowSpacing: 14

                    // Glass Transparency
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Glass Opacity"; color: LiquidTheme.textPrimary; font.family: LiquidTheme.bodyFont; font.pixelSize: 12; font.weight: Font.Medium }
                            Item { Layout.fillWidth: true }
                            Text { text: Math.round(LifeBackend.glassOpacity * 100) + "%"; color: LiquidTheme.accentCyan; font.family: LiquidTheme.bodyFont; font.pixelSize: 12; font.weight: Font.Bold }
                        }
                        Slider {
                            id: glassSlider
                            Layout.fillWidth: true
                            from: 0.35; to: 0.96
                            value: LifeBackend.glassOpacity
                            onMoved: LifeBackend.glassOpacity = value
                            background: Rectangle {
                                x: glassSlider.leftPadding; y: glassSlider.topPadding + glassSlider.availableHeight / 2 - 3
                                width: glassSlider.availableWidth; height: 6; radius: 3; color: Qt.rgba(1,1,1,0.10)
                                Rectangle { width: glassSlider.visualPosition * parent.width; height: 6; radius: 3; color: LiquidTheme.accentCyan }
                            }
                            handle: Rectangle {
                                x: glassSlider.leftPadding + glassSlider.visualPosition * (glassSlider.availableWidth - 16)
                                y: glassSlider.topPadding + glassSlider.availableHeight / 2 - 8
                                width: 16; height: 16; radius: 8; color: "#FFFFFF"; border.width: 2; border.color: LiquidTheme.accentCyan
                            }
                        }
                    }

                    // Background Intensity
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Background Intensity"; color: LiquidTheme.textPrimary; font.family: LiquidTheme.bodyFont; font.pixelSize: 12; font.weight: Font.Medium }
                            Item { Layout.fillWidth: true }
                            Text { text: Math.round(LifeBackend.bgIntensity * 100) + "%"; color: LiquidTheme.accentCyan; font.family: LiquidTheme.bodyFont; font.pixelSize: 12; font.weight: Font.Bold }
                        }
                        Slider {
                            id: bgSlider
                            Layout.fillWidth: true
                            from: 0.20; to: 1.00
                            value: LifeBackend.bgIntensity
                            onMoved: LifeBackend.bgIntensity = value
                            background: Rectangle {
                                x: bgSlider.leftPadding; y: bgSlider.topPadding + bgSlider.availableHeight / 2 - 3
                                width: bgSlider.availableWidth; height: 6; radius: 3; color: Qt.rgba(1,1,1,0.10)
                                Rectangle { width: bgSlider.visualPosition * parent.width; height: 6; radius: 3; color: LiquidTheme.accentBlue }
                            }
                            handle: Rectangle {
                                x: bgSlider.leftPadding + bgSlider.visualPosition * (bgSlider.availableWidth - 16)
                                y: bgSlider.topPadding + bgSlider.availableHeight / 2 - 8
                                width: 16; height: 16; radius: 8; color: "#FFFFFF"; border.width: 2; border.color: LiquidTheme.accentBlue
                            }
                        }
                    }

                    // In-Game Blur Intensity
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "In-Game Blur Intensity"; color: LiquidTheme.textPrimary; font.family: LiquidTheme.bodyFont; font.pixelSize: 12; font.weight: Font.Medium }
                            Item { Layout.fillWidth: true }
                            Text { text: Math.round(LifeBackend.blurIntensity * 100) + "%"; color: LiquidTheme.accentCyan; font.family: LiquidTheme.bodyFont; font.pixelSize: 12; font.weight: Font.Bold }
                        }
                        Slider {
                            id: blurSlider
                            Layout.fillWidth: true
                            from: 0.0; to: 1.5
                            value: LifeBackend.blurIntensity
                            onMoved: LifeBackend.blurIntensity = value
                            background: Rectangle {
                                x: blurSlider.leftPadding; y: blurSlider.topPadding + blurSlider.availableHeight / 2 - 3
                                width: blurSlider.availableWidth; height: 6; radius: 3; color: Qt.rgba(1,1,1,0.10)
                                Rectangle { width: blurSlider.visualPosition * parent.width; height: 6; radius: 3; color: LiquidTheme.accentViolet }
                            }
                            handle: Rectangle {
                                x: blurSlider.leftPadding + blurSlider.visualPosition * (blurSlider.availableWidth - 16)
                                y: blurSlider.topPadding + blurSlider.availableHeight / 2 - 8
                                width: 16; height: 16; radius: 8; color: "#FFFFFF"; border.width: 2; border.color: LiquidTheme.accentViolet
                            }
                        }
                    }

                    // Corner Radius
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            Text { text: "Corner Radius"; color: LiquidTheme.textPrimary; font.family: LiquidTheme.bodyFont; font.pixelSize: 12; font.weight: Font.Medium }
                            Item { Layout.fillWidth: true }
                            Text { text: LifeBackend.cornerRadius + " px"; color: LiquidTheme.accentCyan; font.family: LiquidTheme.bodyFont; font.pixelSize: 12; font.weight: Font.Bold }
                        }
                        Slider {
                            id: radiusSlider
                            Layout.fillWidth: true
                            from: 8; to: 28; stepSize: 1
                            value: LifeBackend.cornerRadius
                            onMoved: LifeBackend.cornerRadius = Math.round(value)
                            background: Rectangle {
                                x: radiusSlider.leftPadding; y: radiusSlider.topPadding + radiusSlider.availableHeight / 2 - 3
                                width: radiusSlider.availableWidth; height: 6; radius: 3; color: Qt.rgba(1,1,1,0.10)
                                Rectangle { width: radiusSlider.visualPosition * parent.width; height: 6; radius: 3; color: LiquidTheme.accentEmerald }
                            }
                            handle: Rectangle {
                                x: radiusSlider.leftPadding + radiusSlider.visualPosition * (radiusSlider.availableWidth - 16)
                                y: radiusSlider.topPadding + radiusSlider.availableHeight / 2 - 8
                                width: 16; height: 16; radius: 8; color: "#FFFFFF"; border.width: 2; border.color: LiquidTheme.accentEmerald
                            }
                        }
                    }
                }

                Rectangle { Layout.fillWidth: true; height: 1; color: LiquidTheme.borderSubtle }

                // Animation Intensity + Reduced Motion
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10
                    Text {
                        text: "Animation Intensity"
                        color: LiquidTheme.textPrimary
                        font.family: LiquidTheme.bodyFont
                        font.pixelSize: 13
                        font.weight: Font.Medium
                    }
                    Item { Layout.fillWidth: true }
                    Repeater {
                        model: [
                            { label: "Off", val: 0.0, red: true },
                            { label: "Subtle", val: 0.65, red: false },
                            { label: "Standard", val: 1.0, red: false },
                            { label: "Expressive", val: 1.35, red: false }
                        ]
                        LiquidButton {
                            compact: true
                            text: modelData.label
                            active: (modelData.red && LifeBackend.reducedMotion) || (!LifeBackend.reducedMotion && Math.abs(LifeBackend.animationIntensity - modelData.val) < 0.12)
                            onClicked: {
                                LifeBackend.reducedMotion = modelData.red
                                LifeBackend.animationIntensity = modelData.val
                            }
                        }
                    }
                }
            }
        }

        // In-Game Snapshot Backups & Database Management
        GlassSurface {
            Layout.fillWidth: true
            implicitHeight: dataCol.implicitHeight + 36
            radius: LiquidTheme.radiusHero
            elevation: 1

            ColumnLayout {
                id: dataCol
                anchors.fill: parent
                anchors.margins: 18
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            text: "Storage, Snapshots & Crash Recovery"
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 16
                            font.weight: Font.Bold
                        }
                        Text {
                            text: LifeBackend.dataPath
                            color: LiquidTheme.textMuted
                            font.family: LiquidTheme.monoFont
                            font.pixelSize: 10
                            elide: Text.ElideMiddle
                            Layout.fillWidth: true
                        }
                    }

                    LiquidButton {
                        primary: true
                        iconName: "export"
                        text: "Create Snapshot"
                        onClicked: {
                            LifeBackend.createBackupSnapshot()
                            settingsView.refreshLists()
                        }
                    }

                    LiquidButton {
                        iconName: "activity"
                        text: "Sync Now"
                        onClicked: LifeBackend.reloadData()
                    }
                }

                Repeater {
                    model: settingsView.backupsList.slice(0, 6)
                    GlassSurface {
                        Layout.fillWidth: true
                        implicitHeight: 46
                        radius: LiquidTheme.radiusControl
                        elevation: 0
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            spacing: 10
                            LiquidIcon { name: "history"; size: 14; color: LiquidTheme.accentCyan }
                            Text {
                                Layout.fillWidth: true
                                text: modelData.fileName + "  ·  " + modelData.dateText + "  (" + modelData.sizeText + ")"
                                color: LiquidTheme.textSecondary
                                font.family: LiquidTheme.bodyFont
                                font.pixelSize: 11
                                elide: Text.ElideRight
                            }
                            LiquidButton {
                                compact: true
                                text: "Restore"
                                onClicked: LifeBackend.restoreBackupSnapshot(modelData.fileName)
                            }
                        }
                    }
                }

                Text {
                    visible: settingsView.backupsList.length === 0
                    text: "Automatic rolling backups are written on every level completion and exit. Click Create Snapshot to save an extra point-in-time backup."
                    color: LiquidTheme.textMuted
                    font.family: LiquidTheme.bodyFont
                    font.pixelSize: 12
                    wrapMode: Text.WordWrap
                    Layout.fillWidth: true
                }
            }
        }
    }
}
