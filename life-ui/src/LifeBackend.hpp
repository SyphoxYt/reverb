#pragma once

#include "LifeModels.hpp"

#include <QFileSystemWatcher>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <map>

namespace lifeui {
    class LifeBackend : public QObject {
        Q_OBJECT

        // Core hero & overview statistics
        Q_PROPERTY(double totalHours READ totalHours NOTIFY dataUpdated)
        Q_PROPERTY(double totalDays READ totalDays NOTIFY dataUpdated)
        Q_PROPERTY(double totalYears READ totalYears NOTIFY dataUpdated)
        Q_PROPERTY(double totalPlaytimeSec READ totalPlaytimeSec NOTIFY dataUpdated)
        Q_PROPERTY(qint64 totalDeaths READ totalDeaths NOTIFY dataUpdated)
        Q_PROPERTY(qint64 totalAttempts READ totalAttempts NOTIFY dataUpdated)
        Q_PROPERTY(int uniqueLevels READ uniqueLevels NOTIFY dataUpdated)
        Q_PROPERTY(int completedLevels READ completedLevels NOTIFY dataUpdated)
        Q_PROPERTY(double longestSessionMinutes READ longestSessionMinutes NOTIFY dataUpdated)
        Q_PROPERTY(double avgSessionMinutes READ avgSessionMinutes NOTIFY dataUpdated)
        Q_PROPERTY(qint64 currentStreak READ currentStreak NOTIFY dataUpdated)
        Q_PROPERTY(qint64 longestStreak READ longestStreak NOTIFY dataUpdated)

        // Personal highlights
        Q_PROPERTY(QString mostPlayedLevel READ mostPlayedLevel NOTIFY dataUpdated)
        Q_PROPERTY(QString mostPlayedHoursText READ mostPlayedHoursText NOTIFY dataUpdated)
        Q_PROPERTY(QString hardestLevelAttempted READ hardestLevelAttempted NOTIFY dataUpdated)
        Q_PROPERTY(QString hardestLevelCompleted READ hardestLevelCompleted NOTIFY dataUpdated)
        Q_PROPERTY(QString hardestDemonAttempted READ hardestDemonAttempted NOTIFY dataUpdated)
        Q_PROPERTY(QString hardestDemonCompleted READ hardestDemonCompleted NOTIFY dataUpdated)
        Q_PROPERTY(QString mostDeathsLevel READ mostDeathsLevel NOTIFY dataUpdated)
        Q_PROPERTY(qint64 mostDeathsCount READ mostDeathsCount NOTIFY dataUpdated)
        Q_PROPERTY(QString mostTimeLevel READ mostTimeLevel NOTIFY dataUpdated)
        Q_PROPERTY(QString mostTimeText READ mostTimeText NOTIFY dataUpdated)

        // Models
        Q_PROPERTY(LevelsFilterModel* levelsModel READ levelsModel CONSTANT)
        Q_PROPERTY(BadgesModel* badgesModel READ badgesModel CONSTANT)
        Q_PROPERTY(HistoryModel* historyModel READ historyModel CONSTANT)

        // Vault summary (preserves badge data)
        Q_PROPERTY(int unlockedBadgesCount READ unlockedBadgesCount NOTIFY dataUpdated)
        Q_PROPERTY(int totalBadgesCount READ totalBadgesCount NOTIFY dataUpdated)
        Q_PROPERTY(double badgeCompletionPct READ badgeCompletionPct NOTIFY dataUpdated)
        Q_PROPERTY(QVariantList showcaseBadges READ showcaseBadges NOTIFY dataUpdated)

        // Theme & Appearance preferences (persisted)
        Q_PROPERTY(QString themeName READ themeName WRITE setThemeName NOTIFY settingsChanged)
        Q_PROPERTY(QString customAccent READ customAccent WRITE setCustomAccent NOTIFY settingsChanged)
        Q_PROPERTY(double bgIntensity READ bgIntensity WRITE setBgIntensity NOTIFY settingsChanged)
        Q_PROPERTY(double glassOpacity READ glassOpacity WRITE setGlassOpacity NOTIFY settingsChanged)
        Q_PROPERTY(double blurIntensity READ blurIntensity WRITE setBlurIntensity NOTIFY settingsChanged)
        Q_PROPERTY(double animationIntensity READ animationIntensity WRITE setAnimationIntensity NOTIFY settingsChanged)
        Q_PROPERTY(int cornerRadius READ cornerRadius WRITE setCornerRadius NOTIFY settingsChanged)
        Q_PROPERTY(bool reducedMotion READ reducedMotion WRITE setReducedMotion NOTIFY settingsChanged)

        // In-Game Overlay viewport & state
        Q_PROPERTY(int viewportWidth READ viewportWidth NOTIFY viewportChanged)
        Q_PROPERTY(int viewportHeight READ viewportHeight NOTIFY viewportChanged)
        Q_PROPERTY(bool panelVisible READ panelVisible NOTIFY panelVisibilityChanged)
        Q_PROPERTY(QString dataPath READ dataPath CONSTANT)
        Q_PROPERTY(QString lastSyncText READ lastSyncText NOTIFY dataUpdated)

    public:
        explicit LifeBackend(QString const& dataFilePath, QObject* parent = nullptr);
        ~LifeBackend() override = default;

        void setViewportSize(int w, int h);
        Q_INVOKABLE void setPanelVisibleState(bool vis);
        Q_INVOKABLE QVariantMap loadPanelGeometry() const;
        Q_INVOKABLE void savePanelGeometry(double x, double y, double width, double height, bool maximized = false);

        double totalHours() const { return m_totalPlaytimeSec / 3600.0; }
        double totalDays() const { return m_totalPlaytimeSec / 86400.0; }
        double totalYears() const { return m_totalPlaytimeSec / (86400.0 * 365.25); }
        double totalPlaytimeSec() const { return m_totalPlaytimeSec; }
        qint64 totalDeaths() const { return m_totalDeaths; }
        qint64 totalAttempts() const { return m_totalAttempts; }
        int uniqueLevels() const { return m_uniqueLevels; }
        int completedLevels() const { return m_completedLevels; }
        double longestSessionMinutes() const { return m_longestSessionSec / 60.0; }
        double avgSessionMinutes() const { return m_avgSessionSec / 60.0; }
        qint64 currentStreak() const { return m_currentStreak; }
        qint64 longestStreak() const { return m_longestStreak; }

        QString mostPlayedLevel() const { return m_mostPlayedLevel; }
        QString mostPlayedHoursText() const { return m_mostPlayedHoursText; }
        QString hardestLevelAttempted() const { return m_hardestLevelAttempted; }
        QString hardestLevelCompleted() const { return m_hardestLevelCompleted; }
        QString hardestDemonAttempted() const { return m_hardestDemonAttempted; }
        QString hardestDemonCompleted() const { return m_hardestDemonCompleted; }
        QString mostDeathsLevel() const { return m_mostDeathsLevel; }
        qint64 mostDeathsCount() const { return m_mostDeathsCount; }
        QString mostTimeLevel() const { return m_mostTimeLevel; }
        QString mostTimeText() const { return m_mostTimeText; }

        LevelsFilterModel* levelsModel() { return &m_levelsFilter; }
        BadgesModel* badgesModel() { return &m_badgesModel; }
        HistoryModel* historyModel() { return &m_historyModel; }

        int unlockedBadgesCount() const { return m_unlockedBadgesCount; }
        int totalBadgesCount() const { return m_totalBadgesCount; }
        double badgeCompletionPct() const { return m_totalBadgesCount > 0 ? (100.0 * m_unlockedBadgesCount / m_totalBadgesCount) : 0.0; }
        QVariantList showcaseBadges() const { return m_showcaseBadgesList; }

        QString themeName() const { return m_themeName; }
        void setThemeName(QString const& val);
        QString customAccent() const { return m_customAccent; }
        void setCustomAccent(QString const& val);
        double bgIntensity() const { return m_bgIntensity; }
        void setBgIntensity(double val);
        double glassOpacity() const { return m_glassOpacity; }
        void setGlassOpacity(double val);
        double blurIntensity() const { return m_blurIntensity; }
        void setBlurIntensity(double val);
        double animationIntensity() const { return m_animationIntensity; }
        void setAnimationIntensity(double val);
        int cornerRadius() const { return m_cornerRadius; }
        void setCornerRadius(int val);
        bool reducedMotion() const { return m_reducedMotion; }
        void setReducedMotion(bool val);

        int viewportWidth() const { return m_viewportWidth; }
        int viewportHeight() const { return m_viewportHeight; }
        bool panelVisible() const { return m_panelVisible; }
        QString dataPath() const { return m_dataPath; }
        QString lastSyncText() const { return m_lastSyncText; }

        Q_INVOKABLE void reloadData();
        Q_INVOKABLE QVariantList getActivitySeries(int rangeMode) const; // 0=7d, 1=30d, 2=12m, 3=AllTime
        Q_INVOKABLE QVariantMap getTodaySummary() const;
        Q_INVOKABLE QVariantList getHeatmapData() const;
        Q_INVOKABLE QVariantList getMilestonesList() const;
        Q_INVOKABLE QVariantList getRecordsList() const;
        Q_INVOKABLE QVariantList getInsightsList() const;
        Q_INVOKABLE QVariantMap getInsightsComparison() const;
        Q_INVOKABLE QVariantList getRaritySummary() const;
        Q_INVOKABLE QVariantList getThemesCatalog() const;
        Q_INVOKABLE void setLevelManualDifficulty(QString const& levelKey, QString const& diffName, int rank, bool isDemon);
        Q_INVOKABLE void toggleShowcaseBadge(QString const& badgeId);
        Q_INVOKABLE bool createBackupSnapshot();
        Q_INVOKABLE QVariantList getBackupsList() const;
        Q_INVOKABLE bool restoreBackupSnapshot(QString const& fileName);
        Q_INVOKABLE bool exportData(QString const& fileUrl);
        Q_INVOKABLE bool importData(QString const& fileUrl);
        Q_INVOKABLE void notifyPanelHidden();
        Q_INVOKABLE QString formatDuration(double seconds) const;
        Q_INVOKABLE QString formatDate(qint64 unixSec) const;

    signals:
        void dataUpdated();
        void settingsChanged();
        void viewportChanged();
        void panelVisibilityChanged();
        void toggleRequested();
        void openRequested();
        void closeRequested();
        void statusToast(QString title, QString body);
        void badgeUnlocked(QVariantMap badgeInfo);

    private:
        void loadJson();
        void appendAction(QVariantMap const& action);
        void rebuildDerivedStats(QVector<LevelEntry> const& levels, QVector<SessionItem> const& sessions);

        QString m_dataPath;
        QString m_actionsPath;
        QString m_backupsDir;
        QFileSystemWatcher m_watcher;
        QTimer m_pollTimer;

        LevelsModel m_levelsModel;
        LevelsFilterModel m_levelsFilter;
        BadgesModel m_badgesModel;
        HistoryModel m_historyModel;

        struct DailyBucket {
            double playtimeSec = 0.0;
            qint64 attempts = 0;
            qint64 deaths = 0;
        };
        std::map<QString, DailyBucket> m_daily;
        QVector<LevelEntry> m_allLevels;
        QVector<SessionItem> m_allSessions;
        QVector<BadgeItem> m_allBadges;
        QSet<QString> m_knownUnlockedIds;
        bool m_initialLoadDone = false;
        QStringList m_showcaseIds;
        QVariantList m_showcaseBadgesList;

        double m_totalPlaytimeSec = 0.0;
        double m_longestSessionSec = 0.0;
        double m_avgSessionSec = 0.0;
        qint64 m_totalAttempts = 0;
        qint64 m_totalDeaths = 0;
        qint64 m_nightOwlMinutes = 0;
        qint64 m_longestStreak = 0;
        qint64 m_currentStreak = 0;
        bool m_secretFlawlessClear = false;
        bool m_secretOneTap = false;
        bool m_secretMarathon500 = false;
        int m_uniqueLevels = 0;
        int m_completedLevels = 0;
        int m_unlockedBadgesCount = 0;
        int m_totalBadgesCount = 0;

        QString m_mostPlayedLevel = "None yet";
        QString m_mostPlayedHoursText = "0m";
        QString m_hardestLevelAttempted = "None yet";
        QString m_hardestLevelCompleted = "None yet";
        QString m_hardestDemonAttempted = "None yet";
        QString m_hardestDemonCompleted = "None yet";
        QString m_mostDeathsLevel = "None yet";
        qint64 m_mostDeathsCount = 0;
        QString m_mostTimeLevel = "None yet";
        QString m_mostTimeText = "0m";
        QString m_lastSyncText = "Just now";

        // Persisted Themes & Customization
        QString m_themeName = "Liquid Glass";
        QString m_customAccent = "";
        double m_bgIntensity = 0.85;
        double m_glassOpacity = 0.78;
        double m_blurIntensity = 0.00;
        double m_animationIntensity = 1.00;
        int m_cornerRadius = 18;
        bool m_reducedMotion = false;

        int m_viewportWidth = 1280;
        int m_viewportHeight = 720;
        bool m_panelVisible = false;
        bool m_reloadPending = false;
    };
}
