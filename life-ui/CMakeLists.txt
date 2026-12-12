cmake_minimum_required(VERSION 3.21)
project(ReverbLife VERSION 1.1.6 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 REQUIRED COMPONENTS
    Core
    Gui
    OpenGL
    Quick
    QuickControls2
    QuickLayouts
    Svg
)

qt_standard_project_setup(REQUIRES 6.5)
qt_policy(SET QTP0004 NEW)

qt_add_library(ReverbLifeCore SHARED
    src/LifeRuntime.cpp
    src/LifeBackend.hpp
    src/LifeBackend.cpp
    src/LifeModels.hpp
    src/LifeModels.cpp
    ../include/life_core_api.hpp
)

set_target_properties(ReverbLifeCore PROPERTIES
    PREFIX ""
    OUTPUT_NAME "ReverbLifeCore"
)

set_source_files_properties(
    qml/theme/LiquidTheme.qml
    qml/theme/Motion.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(ReverbLifeCore
    URI Reverb.Life
    VERSION 1.0
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/Reverb/Life"
    QML_FILES
        qml/main.qml
        qml/theme/LiquidTheme.qml
        qml/theme/Motion.qml
        qml/components/GlassSurface.qml
        qml/components/LiquidIcon.qml
        qml/components/AnimatedCounter.qml
        qml/components/LiquidButton.qml
        qml/components/LiquidToggle.qml
        qml/components/LiquidSidebar.qml
        qml/components/StatCard.qml
        qml/components/ProgressRing.qml
        qml/components/ActivityChart.qml
        qml/components/ContributionHeatmap.qml
        qml/components/BadgeArtwork.qml
        qml/components/BadgeCard.qml
        qml/components/BadgeDetailModal.qml
        qml/components/ThemePreviewCard.qml
        qml/components/ToastBanner.qml
        qml/views/OverviewView.qml
        qml/views/LevelsView.qml
        qml/views/ActivityView.qml
        qml/views/InsightsView.qml
        qml/views/RecordsView.qml
        qml/views/VaultView.qml
        qml/views/HistoryView.qml
        qml/views/SettingsView.qml
    RESOURCES
        qml/assets/reverb-icon.png
)

target_compile_definitions(ReverbLifeCore PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)

target_link_libraries(ReverbLifeCore PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::OpenGL
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::QuickLayouts
    Qt6::Svg
    opengl32
    user32
)
