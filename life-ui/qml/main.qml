import QtQuick
import QtQuick.Layouts
import Reverb.Life

Item {
    id: root

    width: LifeBackend.viewportWidth
    height: LifeBackend.viewportHeight
    focus: true

    Keys.onPressed: function(ev) {
        if ((ev.key === Qt.Key_Escape || ev.key === Qt.Key_X) && LifeBackend.panelVisible) {
            if (badgeModal.isOpen) badgeModal.close()
            else root.closeDashboardAnimated()
            ev.accepted = true
        }
    }

    property int currentSection: 0
    property bool isClosing: false
    property bool isMinimized: false
    property bool isMaximized: false
    property real panelProgress: 0.0

    // Floating Panel geometry inside Geometry Dash viewport
    property real panelX: 50
    property real panelY: 30
    property real panelW: 1060
    property real panelH: 660
    property bool _posInitialized: false

    // Where the player put the panel (loaded from the save, changed only by
    // dragging, resizing or maximizing). panelX/Y/W/H above are what is on
    // screen right now: the wanted layout clamped to the current window.
    //
    // Keeping them apart fixes "Life doesn't remember where I closed it".
    // At startup the width arrives before the height, so the first clamp ran
    // against a 1px-tall window, shrank the panel to its minimum and moved it,
    // and that clamped result then replaced the saved layout.
    property real wantX: 0
    property real wantY: 0
    property real wantW: 0
    property real wantH: 0
    property bool hasWant: false
    property bool _clamping: false

    readonly property int resizeMargin: 8
    function clampPanelWidth(value, available) {
        available = Math.max(1, available)
        return Math.max(Math.min(760, available), Math.min(available, value))
    }
    function clampPanelHeight(value, available) {
        available = Math.max(1, available)
        return Math.max(Math.min(480, available), Math.min(available, value))
    }
    readonly property var sectionTitles: [
        "Career Overview",
        "Levels Library",
        "Activity & Streaks",
        "Personal Insights",
        "Personal Records",
        "Reverb Vault",
        "Session History",
        "Themes & Settings"
    ]

    function clampPanelBounds() {
        // Until both dimensions are real there is nothing sensible to fit to.
        if (root.width < 200 || root.height < 200) return
        var vw = root.width
        var vh = root.height
        if (!_posInitialized) {
            var saved = LifeBackend.loadPanelGeometry()
            if (saved.valid && saved.width > 0 && saved.height > 0) {
                wantW = saved.width
                wantH = saved.height
                wantX = saved.x
                wantY = saved.y
                hasWant = true
                isMaximized = saved.maximized === true
            }
            _posInitialized = true
        }

        _clamping = true
        if (hasWant) {
            // Fit the wanted layout into this window without changing it, so a
            // smaller window (or a startup frame) can never erase it.
            panelW = clampPanelWidth(wantW, vw - 24)
            panelH = clampPanelHeight(wantH, vh - 24)
            var mx = Math.min(12, Math.max(0, (vw - panelW) / 2))
            var my = Math.min(12, Math.max(0, (vh - panelH) / 2))
            panelX = Math.max(mx, Math.min(vw - panelW - mx, wantX))
            panelY = Math.max(my, Math.min(vh - panelH - my, wantY))
        } else {
            // First run: centred default.
            panelW = Math.min(1120, Math.round(vw * 0.86))
            panelH = Math.min(720, Math.round(vh * 0.86))
            panelX = Math.round((vw - panelW) / 2)
            panelY = Math.round((vh - panelH) / 2)
        }
        _clamping = false
    }

    onWidthChanged: clampPanelBounds()
    onHeightChanged: clampPanelBounds()
    Component.onCompleted: clampPanelBounds()

    // Called when the player changed the layout: remember it and save it.
    function savePanelLayout() {
        if (!_posInitialized) return
        wantX = panelX
        wantY = panelY
        wantW = panelW
        wantH = panelH
        hasWant = true
        LifeBackend.savePanelGeometry(panelX, panelY, panelW, panelH, isMaximized)
    }
    Timer {
        id: geometrySaveTimer
        interval: 300
        onTriggered: root.savePanelLayout()
    }
    // Only changes the player makes count; refits to the window do not.
    function queueGeometrySave() {
        if (_posInitialized && !_clamping && LifeBackend.panelVisible) geometrySaveTimer.restart()
    }
    // Flush a pending change right away (closing, game exit).
    function flushGeometrySave() {
        if (geometrySaveTimer.running) {
            geometrySaveTimer.stop()
            savePanelLayout()
        }
    }
    onPanelXChanged: queueGeometrySave()
    onPanelYChanged: queueGeometrySave()
    onPanelWChanged: queueGeometrySave()
    onPanelHChanged: queueGeometrySave()
    onIsMaximizedChanged: queueGeometrySave()

    function openDashboard() {
        closeFinishTimer.stop()
        isClosing = false
        isMinimized = false
        clampPanelBounds()
        if (Motion.reduced) {
            panelProgress = 1.0
        } else {
            panelAnim.stop()
            panelAnim.to = 1.0
            panelAnim.start()
        }
    }

    function closeDashboard(forceNow) {
        if (forceNow) {
            root.flushGeometrySave()
            closeFinishTimer.stop()
            panelAnim.stop()
            if (badgeModal.isOpen) badgeModal.close()
            panelProgress = 0.0
            isClosing = false
            isMinimized = false
            LifeBackend.notifyPanelHidden()
            return
        }
        if (isClosing) return
        root.flushGeometrySave()
        if (badgeModal.isOpen) badgeModal.close()
        isClosing = true
        if (Motion.reduced) {
            panelProgress = 0.0
            isClosing = false
            LifeBackend.notifyPanelHidden()
        } else {
            panelAnim.stop()
            panelAnim.to = 0.0
            panelAnim.start()
            closeFinishTimer.restart()
        }
    }

    // Native key and host callbacks use a no-argument entry point so they
    // cannot accidentally invoke the animated close path with an undefined flag.
    function forceCloseDashboard() {
        // All normal user close routes share the same exit animation.
        closeDashboardAnimated()
    }

    function closeDashboardAnimated() {
        closeDashboard(false)
    }

    function toggleFromShortcut() {
        if (isClosing) {
            closeFinishTimer.stop()
            isClosing = false
            LifeBackend.setPanelVisibleState(true)
            openDashboard()
        } else if (!LifeBackend.panelVisible) {
            LifeBackend.setPanelVisibleState(true)
            openDashboard()
        } else {
            // The Life hotkey is a true toggle: pressing it again always closes,
            // including while the dashboard is minimized.
            closeDashboardAnimated()
        }
    }

    NumberAnimation {
        id: panelAnim
        target: root
        property: "panelProgress"
        duration: Motion.standard
        easing.type: Motion.easeQuint
    }

    Timer {
        id: closeFinishTimer
        interval: Motion.standard
        onTriggered: {
            root.isClosing = false
            root.isMinimized = false
            LifeBackend.notifyPanelHidden()
        }
    }

    // Unlock celebration auto-hide timer
    property var unlockToastData: null
    Timer {
        id: unlockCelebrateTimer
        interval: 4200
        onTriggered: root.unlockToastData = null
    }

    Connections {
        target: LifeBackend
        function onOpenRequested() { root.openDashboard() }
        function onCloseRequested() { root.closeDashboard() }
        function onToggleRequested() { root.toggleFromShortcut() }
        function onStatusToast(title, body) { toastBanner.show(title, body) }
        function onBadgeUnlocked(badgeInfo) {
            root.unlockToastData = badgeInfo
            unlockCelebrateTimer.restart()
        }
    }

    Shortcut {
        sequence: "Escape"
        context: Qt.ApplicationShortcut
        enabled: LifeBackend.panelVisible
        onActivated: {
            if (badgeModal.isOpen) badgeModal.close()
            else root.closeDashboardAnimated()
        }
    }

    // Subtle full-screen dimming veil inside GD when open (not minimized)
    Rectangle {
        anchors.fill: parent
        visible: !root.isMinimized && root.panelProgress > 0.01
        color: LiquidTheme.isArctic ? Qt.rgba(0.05, 0.10, 0.18, 0.20) : Qt.rgba(0.01, 0.02, 0.04, 0.34)
        opacity: root.panelProgress
    }

    // Minimized Floating Capsule inside Geometry Dash
    GlassSurface {
        visible: root.isMinimized && root.panelProgress > 0.01
        width: 340
        height: 48
        x: Math.round((root.width - width) / 2)
        y: Math.max(16, root.height - height - 22)
        radius: LiquidTheme.radiusPill
        elevation: 3
        opacity: root.panelProgress
        accentGlow: Qt.rgba(LiquidTheme.accentCyan.r, LiquidTheme.accentCyan.g, LiquidTheme.accentCyan.b, 0.22)

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 16
            anchors.rightMargin: 10
            spacing: 10

            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: LiquidTheme.accentCyan
            }

            Text {
                Layout.fillWidth: true
                text: "REVERB LIFE · Minimized"
                color: LiquidTheme.textPrimary
                font.family: LiquidTheme.displayFont
                font.pixelSize: 12
                font.weight: Font.DemiBold
            }

            LiquidButton {
                compact: true
                primary: true
                text: "Restore"
                onClicked: root.isMinimized = false
            }

            LiquidButton {
                compact: true
                iconName: "close"
                onClicked: root.forceCloseDashboard()
            }
        }
    }

    // Main In-Game Floating Liquid Glass Panel Window
    Item {
        id: panelFrame

        readonly property real targetX: root.isMaximized ? 18 : root.panelX
        readonly property real targetY: root.isMaximized ? 18 : root.panelY
        readonly property real targetW: root.isMaximized ? Math.max(1, root.width - 36) : root.panelW
        readonly property real targetH: root.isMaximized ? Math.max(1, root.height - 36) : root.panelH

        visible: !root.isMinimized && root.panelProgress > 0.01
        x: targetX
        y: targetY
        width: targetW
        height: targetH
        opacity: root.panelProgress
        scale: Motion.reduced ? 1.0 : (0.94 + 0.06 * root.panelProgress)
        transform: Translate { y: Motion.reduced ? 0 : (1.0 - root.panelProgress) * 14 }

        // Outer ambient panel shadow (soft halo + contact shadow)
        Rectangle {
            anchors.fill: parent
            anchors.margins: -10
            anchors.topMargin: 12
            anchors.bottomMargin: -16
            radius: LiquidTheme.radiusWindow + 10
            color: Qt.rgba(0, 0, 0, LiquidTheme.isArctic ? 0.10 : 0.24)
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: -3
            anchors.topMargin: 7
            anchors.bottomMargin: -9
            radius: LiquidTheme.radiusWindow + 4
            color: Qt.rgba(0, 0, 0, LiquidTheme.isArctic ? 0.18 : 0.42)
        }

        // Translucent Glass Shell with theme-matched background gradient
        Rectangle {
            id: shellBg
            anchors.fill: parent
            radius: LiquidTheme.radiusWindow
            clip: true
            gradient: Gradient {
                GradientStop { position: 0.0; color: LiquidTheme.windowBaseTop }
                GradientStop { position: 0.52; color: LiquidTheme.windowBase }
                GradientStop { position: 1.0; color: LiquidTheme.windowBaseBottom }
            }
            border.width: 1.2
            border.color: LiquidTheme.borderBright

            // Crisp top specular light catch
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.leftMargin: shellBg.radius * 0.45
                anchors.rightMargin: shellBg.radius * 0.45
                height: 1.5
                color: LiquidTheme.isArctic ? Qt.rgba(1, 1, 1, 0.9) : Qt.rgba(1, 1, 1, 0.36)
                z: 2
            }

            // Dynamic Theme Aurora Mesh Orbs
            Rectangle {
                width: 500
                height: 500
                radius: 250
                x: -130 + (root.currentSection * 24)
                y: -150
                opacity: LiquidTheme.isMinimal ? 0.0 : (LiquidTheme.isArctic ? 0.34 : 0.24)
                gradient: Gradient {
                    GradientStop { position: 0.0; color: LiquidTheme.orbColor1 }
                    GradientStop { position: 0.65; color: Qt.rgba(LiquidTheme.orbColor1.r, LiquidTheme.orbColor1.g, LiquidTheme.orbColor1.b, 0.08) }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                Behavior on x { NumberAnimation { duration: Motion.standard + 250; easing.type: Easing.OutCubic } }
            }

            Rectangle {
                width: 540
                height: 540
                radius: 270
                x: parent.width - 330 - (root.currentSection * 20)
                y: parent.height - 320
                opacity: LiquidTheme.isMinimal ? 0.0 : (LiquidTheme.isArctic ? 0.30 : 0.22)
                gradient: Gradient {
                    GradientStop { position: 0.0; color: LiquidTheme.orbColor2 }
                    GradientStop { position: 0.65; color: Qt.rgba(LiquidTheme.orbColor2.r, LiquidTheme.orbColor2.g, LiquidTheme.orbColor2.b, 0.08) }
                    GradientStop { position: 1.0; color: "transparent" }
                }
                Behavior on x { NumberAnimation { duration: Motion.standard + 250; easing.type: Easing.OutCubic } }
            }

            // Inner specular top glaze
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 110
                radius: shellBg.radius
                gradient: Gradient {
                    GradientStop { position: 0.0; color: LiquidTheme.innerSheenTop }
                    GradientStop { position: 1.0; color: "transparent" }
                }
            }

            // Main Split Layout: Sidebar Rail + Right Content
            RowLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 16

                LiquidSidebar {
                    Layout.fillHeight: true
                    currentIndex: root.currentSection
                    onSectionSelected: function(idx) {
                        if (root.currentSection !== idx) {
                            root.currentSection = idx
                            viewFade.restart()
                        }
                    }
                    onDragDelta: function(dx, dy) {
                        if (root.isMaximized) return
                        root.panelX = Math.max(12, Math.min(root.width - root.panelW - 12, root.panelX + dx))
                        root.panelY = Math.max(12, Math.min(root.height - root.panelH - 12, root.panelY + dy))
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    spacing: 14

                    // Draggable Panel Top Bar with Minimize, Maximize/Restore, and Close controls
                    GlassSurface {
                        id: titleBar
                        Layout.fillWidth: true
                        height: 52
                        radius: LiquidTheme.radiusHero
                        elevation: 1

                        MouseArea {
                            anchors.fill: parent
                            // Keep dragging behind the title-bar controls so
                            // the close and maximize buttons always receive taps.
                            z: -1
                            acceptedButtons: Qt.LeftButton
                            cursorShape: root.isMaximized ? Qt.ArrowCursor : Qt.SizeAllCursor
                            property real lastX: 0
                            property real lastY: 0
                            onPressed: function(m) {
                                var pt = mapToItem(root, m.x, m.y)
                                lastX = pt.x
                                lastY = pt.y
                            }
                            onPositionChanged: function(m) {
                                if (!pressed || root.isMaximized) return
                                var pt = mapToItem(root, m.x, m.y)
                                root.panelX = Math.max(12, Math.min(root.width - root.panelW - 12, root.panelX + (pt.x - lastX)))
                                root.panelY = Math.max(12, Math.min(root.height - root.panelH - 12, root.panelY + (pt.y - lastY)))
                                lastX = pt.x
                                lastY = pt.y
                            }
                            onDoubleClicked: root.isMaximized = !root.isMaximized
                        }

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 18
                            anchors.rightMargin: 12
                            spacing: 12

                            ColumnLayout {
                                spacing: 2
                                Text {
                                    text: root.sectionTitles[root.currentSection] || "REVERB LIFE"
                                    color: LiquidTheme.textPrimary
                                    font.family: LiquidTheme.displayFont
                                    font.pixelSize: 16
                                    font.weight: Font.Bold
                                }
                                RowLayout {
                                    spacing: 6
                                    Rectangle {
                                        id: liveDot
                                        width: 6
                                        height: 6
                                        radius: 3
                                        color: LiquidTheme.accentCyan

                                        // Life only re-renders (and copies a full frame
                                        // back to the game) when something animates. An
                                        // endless pulse kept that running every frame, so
                                        // it now pulses a few times on open and rests.
                                        SequentialAnimation on opacity {
                                            running: LifeBackend.panelVisible && !Motion.reduced
                                            loops: 3
                                            NumberAnimation { from: 1.0; to: 0.35; duration: 900; easing.type: Easing.InOutSine }
                                            NumberAnimation { from: 0.35; to: 1.0; duration: 900; easing.type: Easing.InOutSine }
                                        }
                                    }
                                    Text {
                                        text: LiquidTheme.themeName + "  ·  Ctrl+N / Esc"
                                        color: LiquidTheme.textSecondary
                                        font.family: LiquidTheme.bodyFont
                                        font.pixelSize: 10
                                        font.weight: Font.Medium
                                    }
                                }
                            }

                            Item { Layout.fillWidth: true }

                            LiquidButton {
                                compact: true
                                iconName: "activity"
                                text: "Sync"
                                onClicked: {
                                    LifeBackend.reloadData()
                                    toastBanner.show("Synced", "Latest gameplay stats loaded")
                                }
                            }

                            GlassSurface {
                                radius: LiquidTheme.radiusPill
                                elevation: 0
                                implicitWidth: winBtns.implicitWidth + 10
                                implicitHeight: 34

                                Row {
                                    id: winBtns
                                    anchors.centerIn: parent
                                    spacing: 4

                                    LiquidButton {
                                        compact: true
                                        width: 30
                                        height: 26
                                        iconName: "minimize"
                                        onClicked: root.isMinimized = true
                                    }

                                    LiquidButton {
                                        compact: true
                                        width: 30
                                        height: 26
                                        iconName: "maximize"
                                        onClicked: root.isMaximized = !root.isMaximized
                                    }

                                    LiquidButton {
                                        compact: true
                                        width: 30
                                        height: 26
                                        z: 5
                                        iconName: "close"
                                        accent: LiquidTheme.accentCoral
                                        onClicked: root.forceCloseDashboard()
                                    }
                                }
                            }
                        }
                    }

                    // Active View Stage
                    Item {
                        id: viewStage
                        Layout.fillWidth: true
                        Layout.fillHeight: true

                        property real viewTransition: 1.0

                        NumberAnimation {
                            id: viewFade
                            target: viewStage
                            property: "viewTransition"
                            from: Motion.reduced ? 1.0 : 0.0
                            to: 1.0
                            duration: Motion.standard
                            easing.type: Motion.easeOut
                        }

                        opacity: viewTransition
                        transform: Translate { y: Motion.reduced ? 0 : (1.0 - viewStage.viewTransition) * 8 }

                        StackLayout {
                            anchors.fill: parent
                            currentIndex: root.currentSection

                            OverviewView {
                                onNavigateRequested: function(idx) {
                                    root.currentSection = idx
                                    viewFade.restart()
                                }
                            }
                            LevelsView {}
                            ActivityView {}
                            InsightsView {}
                            RecordsView {}
                            VaultView {
                                onBadgeSelected: function(data) {
                                    badgeModal.openWith(data)
                                }
                            }
                            HistoryView {}
                            SettingsView {}
                        }
                    }
                }
            }

            // Corner Resize Visual Grip
            Canvas {
                visible: !root.isMaximized
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.rightMargin: 8
                anchors.bottomMargin: 8
                width: 14
                height: 14
                opacity: 0.45
                onPaint: {
                    var ctx = getContext("2d")
                    ctx.reset()
                    ctx.strokeStyle = LiquidTheme.textSecondary.toString()
                    ctx.lineWidth = 1.4
                    ctx.lineCap = "round"
                    ctx.beginPath()
                    ctx.moveTo(4, 12); ctx.lineTo(12, 4)
                    ctx.moveTo(8, 12); ctx.lineTo(12, 8)
                    ctx.stroke()
                }
            }

            // Toast Notification
            ToastBanner {
                id: toastBanner
                anchors.top: parent.top
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.topMargin: 16
                z: 40
            }

            // Vault Achievement Unlock Reveal Banner
            GlassSurface {
                visible: root.unlockToastData !== null
                anchors.bottom: parent.bottom
                anchors.right: parent.right
                anchors.margins: 22
                width: 340
                height: 78
                radius: LiquidTheme.radiusCard
                elevation: 3
                z: 45
                accentGlow: root.unlockToastData
                    ? Qt.rgba(LiquidTheme.rarityPrimary(root.unlockToastData.rarity).r,
                              LiquidTheme.rarityPrimary(root.unlockToastData.rarity).g,
                              LiquidTheme.rarityPrimary(root.unlockToastData.rarity).b, 0.28)
                    : Qt.rgba(0, 0, 0, 0)

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: 12
                    spacing: 12
                    BadgeArtwork {
                        size: 52
                        artType: root.unlockToastData ? root.unlockToastData.artType : "prism_focus"
                        rarity: root.unlockToastData ? root.unlockToastData.rarity : "Common"
                        unlocked: true
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 2
                        Text {
                            text: root.unlockToastData ? ("VAULT UNLOCK · " + root.unlockToastData.rarity.toUpperCase()) : ""
                            color: root.unlockToastData ? LiquidTheme.rarityPrimary(root.unlockToastData.rarity) : LiquidTheme.accentCyan
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }
                        Text {
                            text: root.unlockToastData ? root.unlockToastData.name : ""
                            color: LiquidTheme.textPrimary
                            font.family: LiquidTheme.displayFont
                            font.pixelSize: 14
                            font.weight: Font.Bold
                            elide: Text.ElideRight
                        }
                        Text {
                            text: root.unlockToastData ? root.unlockToastData.description : ""
                            color: LiquidTheme.textSecondary
                            font.family: LiquidTheme.bodyFont
                            font.pixelSize: 11
                            elide: Text.ElideRight
                            Layout.fillWidth: true
                        }
                    }
                }
            }

            // Vault Detail Modal
            BadgeDetailModal {
                id: badgeModal
                z: 50
            }
        }

        // In-GD 8-Way Panel Edge & Corner Resize Handles
        MouseArea {
            visible: !root.isMaximized
            anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom
            anchors.topMargin: root.resizeMargin * 2; anchors.bottomMargin: root.resizeMargin * 2
            width: root.resizeMargin
            cursorShape: Qt.SizeHorCursor
            property real startX: 0; property real startW: 0
            onPressed: function(m) { startX = mapToItem(root, m.x, m.y).x; startW = root.panelW }
            onPositionChanged: function(m) {
                if (!pressed) return
                var cur = mapToItem(root, m.x, m.y).x
                root.panelW = root.clampPanelWidth(startW + (cur - startX), root.width - root.panelX - 12)
            }
        }
        MouseArea {
            visible: !root.isMaximized
            anchors.bottom: parent.bottom; anchors.left: parent.left; anchors.right: parent.right
            anchors.leftMargin: root.resizeMargin * 2; anchors.rightMargin: root.resizeMargin * 2
            height: root.resizeMargin
            cursorShape: Qt.SizeVerCursor
            property real startY: 0; property real startH: 0
            onPressed: function(m) { startY = mapToItem(root, m.x, m.y).y; startH = root.panelH }
            onPositionChanged: function(m) {
                if (!pressed) return
                var cur = mapToItem(root, m.x, m.y).y
                root.panelH = root.clampPanelHeight(startH + (cur - startY), root.height - root.panelY - 12)
            }
        }
        MouseArea {
            visible: !root.isMaximized
            anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom
            anchors.topMargin: root.resizeMargin * 2; anchors.bottomMargin: root.resizeMargin * 2
            width: root.resizeMargin
            cursorShape: Qt.SizeHorCursor
            property real startX: 0; property real origX: 0; property real origW: 0
            onPressed: function(m) { startX = mapToItem(root, m.x, m.y).x; origX = root.panelX; origW = root.panelW }
            onPositionChanged: function(m) {
                if (!pressed) return
                var dx = mapToItem(root, m.x, m.y).x - startX
                var newW = root.clampPanelWidth(origW - dx, origX + origW - 12)
                root.panelX = origX + (origW - newW)
                root.panelW = newW
            }
        }
        MouseArea {
            visible: !root.isMaximized
            anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right
            anchors.leftMargin: root.resizeMargin * 2; anchors.rightMargin: root.resizeMargin * 2
            height: root.resizeMargin
            cursorShape: Qt.SizeVerCursor
            property real startY: 0; property real origY: 0; property real origH: 0
            onPressed: function(m) { startY = mapToItem(root, m.x, m.y).y; origY = root.panelY; origH = root.panelH }
            onPositionChanged: function(m) {
                if (!pressed) return
                var dy = mapToItem(root, m.x, m.y).y - startY
                var newH = root.clampPanelHeight(origH - dy, origY + origH - 12)
                root.panelY = origY + (origH - newH)
                root.panelH = newH
            }
        }
        // Bottom-Right Corner Resize
        MouseArea {
            visible: !root.isMaximized
            anchors.right: parent.right; anchors.bottom: parent.bottom
            width: root.resizeMargin * 2; height: root.resizeMargin * 2
            cursorShape: Qt.SizeFDiagCursor
            property real startX: 0; property real startY: 0; property real origW: 0; property real origH: 0
            onPressed: function(m) {
                var p = mapToItem(root, m.x, m.y)
                startX = p.x; startY = p.y; origW = root.panelW; origH = root.panelH
            }
            onPositionChanged: function(m) {
                if (!pressed) return
                var p = mapToItem(root, m.x, m.y)
                root.panelW = root.clampPanelWidth(origW + (p.x - startX), root.width - root.panelX - 12)
                root.panelH = root.clampPanelHeight(origH + (p.y - startY), root.height - root.panelY - 12)
            }
        }
        // Bottom-Left Corner Resize
        MouseArea {
            visible: !root.isMaximized
            anchors.left: parent.left; anchors.bottom: parent.bottom
            width: root.resizeMargin * 2; height: root.resizeMargin * 2
            cursorShape: Qt.SizeBDiagCursor
            property real startX: 0; property real startY: 0; property real origX: 0; property real origW: 0; property real origH: 0
            onPressed: function(m) {
                var p = mapToItem(root, m.x, m.y)
                startX = p.x; startY = p.y; origX = root.panelX; origW = root.panelW; origH = root.panelH
            }
            onPositionChanged: function(m) {
                if (!pressed) return
                var p = mapToItem(root, m.x, m.y)
                var newW = root.clampPanelWidth(origW - (p.x - startX), origX + origW - 12)
                root.panelX = origX + (origW - newW)
                root.panelW = newW
                root.panelH = root.clampPanelHeight(origH + (p.y - startY), root.height - root.panelY - 12)
            }
        }
        // Top-Right Corner Resize
        MouseArea {
            visible: !root.isMaximized
            anchors.right: parent.right; anchors.top: parent.top
            width: root.resizeMargin * 2; height: root.resizeMargin * 2
            cursorShape: Qt.SizeBDiagCursor
            property real startX: 0; property real startY: 0; property real origY: 0; property real origW: 0; property real origH: 0
            onPressed: function(m) {
                var p = mapToItem(root, m.x, m.y)
                startX = p.x; startY = p.y; origY = root.panelY; origW = root.panelW; origH = root.panelH
            }
            onPositionChanged: function(m) {
                if (!pressed) return
                var p = mapToItem(root, m.x, m.y)
                root.panelW = root.clampPanelWidth(origW + (p.x - startX), root.width - root.panelX - 12)
                var newH = root.clampPanelHeight(origH - (p.y - startY), origY + origH - 12)
                root.panelY = origY + (origH - newH)
                root.panelH = newH
            }
        }
        // Top-Left Corner Resize
        MouseArea {
            visible: !root.isMaximized
            anchors.left: parent.left; anchors.top: parent.top
            width: root.resizeMargin * 2; height: root.resizeMargin * 2
            cursorShape: Qt.SizeFDiagCursor
            property real startX: 0; property real startY: 0; property real origX: 0; property real origY: 0; property real origW: 0; property real origH: 0
            onPressed: function(m) {
                var p = mapToItem(root, m.x, m.y)
                startX = p.x; startY = p.y; origX = root.panelX; origY = root.panelY; origW = root.panelW; origH = root.panelH
            }
            onPositionChanged: function(m) {
                if (!pressed) return
                var p = mapToItem(root, m.x, m.y)
                var newW = root.clampPanelWidth(origW - (p.x - startX), origX + origW - 12)
                var newH = root.clampPanelHeight(origH - (p.y - startY), origY + origH - 12)
                root.panelX = origX + (origW - newW)
                root.panelY = origY + (origH - newH)
                root.panelW = newW
                root.panelH = newH
            }
        }
    }
}
