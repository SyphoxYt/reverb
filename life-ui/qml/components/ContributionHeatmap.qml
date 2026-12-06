import QtQuick
import QtQuick.Layouts
import Reverb.Life

GlassSurface {
    id: heatCard

    property var cells: []
    property int hoveredIndex: -1

    radius: LiquidTheme.radiusHero
    elevation: 1

    function refresh() {
        cells = LifeBackend.getHeatmapData()
        hoveredIndex = -1
    }

    Component.onCompleted: refresh()
    Connections {
        target: LifeBackend
        function onDataUpdated() { heatCard.refresh() }
    }

    function cellColor(intensity, isHov) {
        if (intensity <= 0.01) {
            return LiquidTheme.isArctic
                ? (isHov ? Qt.rgba(0.06, 0.12, 0.24, 0.22) : Qt.rgba(0.06, 0.12, 0.24, 0.09))
                : (isHov ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(1, 1, 1, 0.055))
        }
        var c = LiquidTheme.accentCyan
        var a = intensity < 0.40 ? 0.36 : (intensity < 0.65 ? 0.56 : (intensity < 0.85 ? 0.78 : 0.96))
        if (isHov) a = Math.min(1.0, a + 0.18)
        return Qt.rgba(c.r, c.g, c.b, a)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 18
        spacing: 12

        RowLayout {
            Layout.fillWidth: true

            ColumnLayout {
                spacing: 2
                Text {
                    text: "26-Week Activity Heatmap"
                    color: LiquidTheme.textPrimary
                    font.family: LiquidTheme.displayFont
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                }
                Text {
                    text: hoveredIndex >= 0 && hoveredIndex < cells.length
                        ? (cells[hoveredIndex].displayDate + " · " + cells[hoveredIndex].durationText
                           + " · " + cells[hoveredIndex].attempts + " att · " + cells[hoveredIndex].deaths + " deaths")
                        : "Hover any cell to inspect daily playtime, attempts, and deaths"
                    color: hoveredIndex >= 0 ? LiquidTheme.accentCyan : LiquidTheme.textMuted
                    font.family: LiquidTheme.bodyFont
                    font.pixelSize: 12
                }
            }

            Item { Layout.fillWidth: true }

            // Legend strip
            Row {
                spacing: 4
                Text {
                    text: "Less"
                    color: LiquidTheme.textMuted
                    font.family: LiquidTheme.bodyFont
                    font.pixelSize: 10
                    anchors.verticalCenter: parent.verticalCenter
                }
                Repeater {
                    model: [0.0, 0.25, 0.55, 0.75, 0.95]
                    Rectangle {
                        width: 11
                        height: 11
                        radius: 3
                        color: heatCard.cellColor(modelData, false)
                        border.width: 1
                        border.color: Qt.rgba(1, 1, 1, 0.12)
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }
                Text {
                    text: "More"
                    color: LiquidTheme.textMuted
                    font.family: LiquidTheme.bodyFont
                    font.pixelSize: 10
                    anchors.verticalCenter: parent.verticalCenter
                }
            }
        }

        // 26 columns x 7 rows responsive heatmap grid
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: 112

            Grid {
                id: grid
                anchors.centerIn: parent
                rows: 7
                columns: 26
                flow: Grid.TopToBottom
                spacing: 4

                readonly property real cellSize: Math.max(9, Math.min(15, (parent.width - 25 * 4) / 26))

                Repeater {
                    model: heatCard.cells.length

                    Rectangle {
                        readonly property var c: heatCard.cells[index]
                        readonly property bool isHov: heatCard.hoveredIndex === index

                        width: grid.cellSize
                        height: grid.cellSize
                        radius: Math.max(2, grid.cellSize * 0.26)
                        color: heatCard.cellColor(c ? c.intensity : 0, isHov)
                        border.width: isHov ? 1.3 : 1
                        border.color: isHov ? "#FFFFFF" : Qt.rgba(1, 1, 1, c && c.intensity > 0 ? 0.20 : 0.06)
                        scale: isHov && !Motion.reduced ? 1.25 : 1.0

                        Behavior on scale { NumberAnimation { duration: Motion.micro; easing.type: Motion.easeOut } }
                        Behavior on color { ColorAnimation { duration: Motion.micro } }

                        MouseArea {
                            anchors.fill: parent
                            hoverEnabled: true
                            onEntered: heatCard.hoveredIndex = index
                            onExited: if (heatCard.hoveredIndex === index) heatCard.hoveredIndex = -1
                        }
                    }
                }
            }
        }
    }
}
